#ifndef FF_H
#define FF_H
#include <stddef.h>
typedef unsigned int UINT; typedef int FRESULT; typedef struct { unsigned pos; } FIL;
#define FR_OK 0
#define FA_READ 1
#define FA_WRITE 2
#define FA_OPEN_ALWAYS 4
FRESULT f_open(FIL *,const char *,int); FRESULT f_read(FIL *,void *,UINT,UINT *); FRESULT f_write(FIL *,const void *,UINT,UINT *); FRESULT f_sync(FIL *); FRESULT f_close(FIL *);
#endif
