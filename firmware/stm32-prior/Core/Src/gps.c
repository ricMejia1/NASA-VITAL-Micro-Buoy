#include "gps.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <math.h>

void GPS_Init(GPS_State *s) { memset(s,0,sizeof *s); }
void GPS_Invalidate(GPS_State *s) { s->fix=0; s->utc_valid=0; s->sats_valid=0; s->collecting=0; s->len=0; }
int GPS_HasFix(const GPS_State *s,uint32_t now) { return s->fix && (uint32_t)(now-s->fix_tick)<GPS_FIX_TIMEOUT_MS; }
int GPS_HasUTC(const GPS_State *s,uint32_t now) { return GPS_HasFix(s,now) && s->utc_valid && s->utc_epoch==s->epoch && (uint32_t)(now-s->utc_tick)<GPS_FIX_TIMEOUT_MS; }
int GPS_HasSatellites(const GPS_State *s,uint32_t now) { return GPS_HasFix(s,now) && s->sats_valid && s->gga_epoch==s->epoch && (uint32_t)(now-s->gga_tick)<GPS_FIX_TIMEOUT_MS; }
static int hex(char c) { if(c>='0'&&c<='9')return c-'0'; if(c>='A'&&c<='F')return c-'A'+10; if(c>='a'&&c<='f')return c-'a'+10; return -1; }
static int digits(const char *p,unsigned n) { for(unsigned i=0;i<n;i++) if(!isdigit((unsigned char)p[i])) return 0; return 1; }
static int time_field(const char *p,unsigned *seconds) {
    if(strlen(p)<6 || !digits(p,6)) return 0;
    if(p[6]) { if(p[6]!='.'|| !p[7]) return 0; for(const char *q=p+7;*q;q++) if(!isdigit((unsigned char)*q)) return 0; }
    unsigned h=(p[0]-'0')*10+p[1]-'0', m=(p[2]-'0')*10+p[3]-'0', z=(p[4]-'0')*10+p[5]-'0';
    if(h>23||m>59||z>59)return 0;
    *seconds=h*3600+m*60+z; return 1;
}
static int date_field(const char *p,unsigned *year,unsigned *month,unsigned *day) {
    if(strlen(p)!=6||!digits(p,6))return 0;
    *day=(p[0]-'0')*10+p[1]-'0'; *month=(p[2]-'0')*10+p[3]-'0'; *year=2000+(p[4]-'0')*10+p[5]-'0';
    static const unsigned d[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(*month<1||*month>12||*day<1)return 0;
    unsigned max=d[*month-1]+(*month==2 && (*year%4==0 && (*year%100!=0||*year%400==0)));
    return *day<=max;
}
static int coord(const char *p,const char *h,int longitude,double *out) {
    unsigned before=longitude?5:4; size_t n=strlen(p); if(n<before||!digits(p,before))return 0;
    if(n>before) { if(p[before]!='.' || n==before+1)return 0; for(size_t i=before+1;i<n;i++) if(!isdigit((unsigned char)p[i]))return 0; }
    if(strlen(h)!=1 || (longitude ? (h[0]!='E'&&h[0]!='W') : (h[0]!='N'&&h[0]!='S'))) return 0;
    double raw=strtod(p,0); unsigned deg=(unsigned)(raw/100); double min=raw-deg*100; unsigned limit=longitude?180:90;
    if(min>=60 || deg>limit || (deg==limit && min>0))return 0;
    *out=(deg+min/60.0)*((h[0]=='S'||h[0]=='W')?-1.0:1.0); return 1;
}
static int integer(const char *p,unsigned max,unsigned *v) { if(!*p)return 0; unsigned x=0; for(;*p;p++){ if(!isdigit((unsigned char)*p)||x>max)return 0; x=x*10+(unsigned)(*p-'0'); } if(x>max)return 0; *v=x; return 1; }
static void sentence(GPS_State *s,uint32_t now) {
    char *star=strchr(s->line,'*'); if(!star||strlen(star)!=3||hex(star[1])<0||hex(star[2])<0) {s->malformed++;return;}
    unsigned sum=0; for(char *p=s->line+1;p<star;p++)sum^=(unsigned char)*p;
    if(sum!=(unsigned)((hex(star[1])<<4)|hex(star[2]))) {s->checksum_errors++;return;}
    s->valid_nmea++; *star=0;
    char *f[24]; unsigned count=1; f[0]=s->line; for(char *p=s->line;*p;p++) if(*p==',') { *p=0; if(count<24) f[count++]=p+1; }
    int rmc=!strcmp(f[0],"$GPRMC")||!strcmp(f[0],"$GNRMC");
    int gga=!strcmp(f[0],"$GPGGA")||!strcmp(f[0],"$GNGGA");
    if(!rmc&&!gga)return;
    unsigned epoch; if(count<(rmc?10U:8U)||!time_field(f[1],&epoch)) {s->malformed++;return;}
    /* Ignore older epochs while the current position is fresh. The modular
       comparison permits midnight rollover; a jump of 12 hours is ambiguous. */
    if (s->epoch_seen && (uint32_t)(now-s->epoch_tick)<GPS_FIX_TIMEOUT_MS) {
        unsigned delta = (epoch + 86400U - s->last_epoch) % 86400U;
        if (delta >= 43200U) return;
    }
    if(rmc) {
        if(strcmp(f[2],"A") && strcmp(f[2],"V")) {s->malformed++;return;}
        if(!strcmp(f[2],"V")) { s->epoch_seen=1;s->last_epoch=epoch;s->epoch_tick=now;GPS_Invalidate(s); return; }
        double lat,lon; unsigned y,m,d;
        if(!coord(f[3],f[4],0,&lat)||!coord(f[5],f[6],1,&lon)||!date_field(f[9],&y,&m,&d)) {s->malformed++;return;}
        s->epoch_seen=1;s->last_epoch=epoch;s->epoch_tick=now;
        s->lat=lat;s->lon=lon;s->fix=1;s->ever_fix=1;s->fix_tick=now;s->epoch=epoch;
        s->utc_epoch=epoch;s->utc_tick=now;s->utc_valid=1;
        s->utc[0]='2';s->utc[1]='0';s->utc[2]=f[9][4];s->utc[3]=f[9][5];s->utc[4]='-';
        s->utc[5]=f[9][2];s->utc[6]=f[9][3];s->utc[7]='-';s->utc[8]=f[9][0];s->utc[9]=f[9][1];s->utc[10]='T';
        memcpy(s->utc+11,f[1],2);s->utc[13]=':';memcpy(s->utc+14,f[1]+2,2);s->utc[16]=':';memcpy(s->utc+17,f[1]+4,2);s->utc[19]='Z';s->utc[20]=0;
    } else {
        unsigned quality,sats; if(!integer(f[6],8,&quality)||!integer(f[7],99,&sats)) {s->malformed++;return;}
        if(!quality) { s->epoch_seen=1;s->last_epoch=epoch;s->epoch_tick=now;GPS_Invalidate(s); return; }
        double lat,lon; if(!coord(f[2],f[3],0,&lat)||!coord(f[4],f[5],1,&lon)) {s->malformed++;return;}
        s->epoch_seen=1;s->last_epoch=epoch;s->epoch_tick=now;
        s->lat=lat;s->lon=lon;s->fix=1;s->ever_fix=1;s->fix_tick=now;s->epoch=epoch;
        s->sats=sats;s->sats_valid=1;s->gga_epoch=epoch;s->gga_tick=now;
    }
}
void GPS_Feed(GPS_State *s,char c,uint32_t now) {
    if(c=='$') {s->len=0;s->collecting=1;}
    if(!s->collecting)return;
    if(c=='\r'||c=='\n') { s->line[s->len]=0;s->collecting=0;s->sentences++;sentence(s,now);return; }
    if((unsigned char)c<32||(unsigned char)c>126) {s->collecting=0;s->malformed++;return;}
    if(s->len>=sizeof(s->line)-1) {s->collecting=0;s->sentence_overflows++;return;}
    s->line[s->len++]=c;
}
