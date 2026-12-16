#include "gps.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static void feed(GPS_State *s,const char *body,unsigned t) { unsigned x=0; for(const char *p=body;*p;p++)x^=(unsigned char)*p; char b[256];snprintf(b,sizeof b,"$%s*%02X\r\n",body,x);for(char *p=b;*p;p++)GPS_Feed(s,*p,t); }
int main(void) {
 GPS_State s; GPS_Init(&s);
 feed(&s,"GPRMC,123519,A,4807.038,N,01131.000,E,0,0,230326,,,A",100);
 assert(GPS_HasFix(&s,100));assert(fabs(s.lat-48.1173)<0.000001);assert(fabs(s.lon-11.5166666667)<0.000001);assert(!strcmp(s.utc,"2026-03-23T12:35:19Z"));
 feed(&s,"GNGGA,123519,4807.038,N,01131.000,E,1,08,1.0,0,M,0,M,,",200);assert(GPS_HasSatellites(&s,200)&&s.sats==8); assert(GPS_HasUTC(&s,200));
 feed(&s,"GNGGA,123520,4807.038,N,01131.000,E,1,04,1.0,0,M,0,M,,",300);assert(!GPS_HasUTC(&s,300));assert(GPS_HasSatellites(&s,300)&&s.sats==4);
 feed(&s,"GNRMC,123520,A,3450.000,S,05830.000,W,0,0,290224,,,A",400);assert(fabs(s.lat+34.8333333333)<0.000001 && fabs(s.lon+58.5)<0.000001);assert(GPS_HasSatellites(&s,400));
 feed(&s,"GPGGA,123519,,,,,0,00,1.0,0,M,0,M,,",450);assert(GPS_HasFix(&s,450) && s.epoch==45320);
 feed(&s,"GPRMC,123521,A,9000.000,N,18000.000,E,0,0,010126,,,A",500);assert(s.lat==90 && s.lon==180 && !GPS_HasSatellites(&s,500));
 unsigned bad=s.malformed;feed(&s,"GPRMC,123522,A,9000.001,N,18000.000,E,0,0,010126,,,A",600);assert(s.malformed==bad+1);
 bad=s.malformed;feed(&s,"GPRMC,123522,A,4807.038,N,01131.000,E,0,0,290225,,,A",600);assert(s.malformed==bad+1);
 feed(&s,"GPGGA,123522,4807.038,N,01131.000,E,0,00,1.0,0,M,0,M,,",700);assert(!GPS_HasFix(&s,700));
 feed(&s,"GPGGA,123522,4807.038,N,01131.000,E,1,00,1.0,0,M,0,M,,",750);assert(GPS_HasSatellites(&s,750) && s.sats==0);
 feed(&s,"GPRMC,123523,A,4807.038,N,01131.000,E,0,0,230326,,,A",800);assert(!GPS_HasFix(&s,15800));
 feed(&s,"GNRMC,123524,V,,,,,,,230326,,,N",900);assert(!GPS_HasFix(&s,900));
 feed(&s,"GPRMC,123523,A,4807.038,N,01131.000,E,0,0,230326,,,A",901);assert(!GPS_HasFix(&s,901));
 unsigned c=s.checksum_errors;const char *wrong="$GPRMC,123519,A,4807.038,N,01131.000,E,0,0,230326*00\r\n";while(*wrong) GPS_Feed(&s,*wrong++,1000);assert(s.checksum_errors==c+1);
 bad=s.malformed;feed(&s,"GPRMC,123525,A,,,,,,,230326",1100);assert(s.malformed==bad+1);
 GPS_Feed(&s,'$',1200);for(int i=0;i<200;i++)GPS_Feed(&s,'X',1200);assert(s.sentence_overflows==1);
 GPS_Feed(&s,'$',1300);GPS_Feed(&s,'G',1300);assert(s.collecting);GPS_Invalidate(&s);assert(!s.collecting && !GPS_HasFix(&s,1300));
 GPS_Init(&s);
 feed(&s,"GPRMC,235959,A,4807.038,N,01131.000,E,0,0,311226,,,A",100);
 feed(&s,"GPRMC,000000,A,4807.038,N,01131.000,E,0,0,010127,,,A",200);
 assert(GPS_HasFix(&s,200) && s.epoch==0);
 feed(&s,"GNRMC,235958,V,,,,,,,311226,,,N",300);
 assert(GPS_HasFix(&s,300) && s.epoch==0);
 puts("GPS parser tests passed");return 0;
}
