#include "session.h"
#include "FatFs/ff.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char data[200]; static unsigned size; static int fail_open, fail_read, fail_write, short_write, fail_sync, fail_close;
FRESULT f_open(FIL *f,const char *p,int flags){(void)p;(void)flags;f->pos=0;return fail_open;}
FRESULT f_read(FIL *f,void *out,UINT want,UINT *read){if(fail_read)return 1;unsigned rem=size-f->pos;*read=rem<want?rem:want;memcpy(out,data+f->pos,*read);f->pos+=*read;return 0;}
FRESULT f_write(FIL *f,const void *in,UINT want,UINT *written){if(fail_write){*written=0;return 1;}if(short_write)want=4;memcpy(data+f->pos,in,want);f->pos+=want;size=f->pos;*written=want;return 0;}
FRESULT f_sync(FIL *f){(void)f;return fail_sync;}
FRESULT f_close(FIL *f){(void)f;return fail_close;}
int main(void){uint32_t id=99;
 assert(Session_Advance(&id)&&id==1);assert(Session_Advance(&id)&&id==2);
 fail_open=1;assert(!Session_Advance(&id)&&id==2);fail_open=0;
 fail_read=1;assert(!Session_Advance(&id)&&id==2);fail_read=0;
 fail_write=1;assert(!Session_Advance(&id)&&id==2);fail_write=0;
 fail_sync=1;assert(!Session_Advance(&id)&&id==2);fail_sync=0;
 assert(Session_Advance(&id)&&id==4);
 fail_close=1;assert(!Session_Advance(&id)&&id==4);fail_close=0;
 assert(Session_Advance(&id)&&id==6);
 short_write=1;assert(!Session_Advance(&id)&&id==6);short_write=0;
 assert(!Session_Advance(&id)&&id==6);size-=4;
 data[size++]='0';assert(!Session_Advance(&id)&&id==6);size--;
 data[0]='Z';assert(!Session_Advance(&id));
 puts("session journal mock tests passed");return 0;}
