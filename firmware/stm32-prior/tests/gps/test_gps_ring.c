#include "gps_ring.h"
#include "gps.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void send(GPS_Ring *r,const char *s) { while(*s) GPS_RingPush(r,(unsigned char)*s++); }
static void drain(GPS_Ring *r,GPS_State *s,unsigned t) { uint8_t c; while(GPS_RingPop(r,&c)) GPS_Feed(s,(char)c,t); }
int main(void) {
 static GPS_Ring r; GPS_State s; GPS_Init(&s); uint8_t c;
 assert(!GPS_RingPop(&r,&c)); assert(!GPS_HasFix(&s,100));
 const char *line="$GPRMC,123519,A,4807.038,N,01131.000,E,0,0,230326,,,A*";
 unsigned x=0;for(const char *p=line+1;*p && *p!='*';p++)x^=(unsigned char)*p;
 char full[128];snprintf(full,sizeof full,"%s%02X\r\n",line,x);
 for(unsigned i=0;i<5000;i++){GPS_RingPush(&r,(uint8_t)i);assert(GPS_RingPop(&r,&c));assert(c==(uint8_t)i);}
 size_t n=strlen(full);for(size_t i=0;i<n/2;i++)GPS_RingPush(&r,(uint8_t)full[i]);drain(&r,&s,100);assert(!GPS_HasFix(&s,100));
 send(&r,full+n/2);send(&r,full);drain(&r,&s,110);assert(GPS_HasFix(&s,110));assert(s.valid_nmea==2);
 for(unsigned i=0;i<GPS_RING_SIZE+20;i++) { GPS_RingPush(&r,'x'); }
 assert(r.dropped==21);
 r.out=r.in; GPS_Invalidate(&s);assert(!GPS_HasFix(&s,120));
 send(&r,"$GPRMC,broken*00\r\n");send(&r,full);drain(&r,&s,130);assert(GPS_HasFix(&s,130));
 assert(!GPS_HasFix(&s,15130));send(&r,full);drain(&r,&s,15131);assert(GPS_HasFix(&s,15131));
 puts("GPS ring and stream tests passed");return 0;
}
