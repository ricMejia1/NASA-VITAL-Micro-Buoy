#include "session.h"
#include "FatFs/ff.h"
#include <stdio.h>
#include <string.h>
#define SESSION_MAX_BOOTS 100000U

/* SESSION.DAT is append-only: eight uppercase hex digits plus newline per boot.
   Never use a value unless its record was synced and the file closed. A partial,
   corrupt or non-monotonic journal is refused, rather than repaired. */
int Session_Advance(uint32_t *session)
{
    FIL file; FRESULT result; UINT count; char record[10];
    uint32_t previous=0;
    if (!session) return 0;
    result=f_open(&file,"SESSION.DAT",FA_READ|FA_WRITE|FA_OPEN_ALWAYS);
    if(result!=FR_OK) return 0;
    for (;;) {
        result=f_read(&file,record,9,&count);
        if(result!=FR_OK) goto fail;
        if(count==0) break;
        if(count!=9 || record[8]!='\n') goto fail;
        uint32_t value=0;
        for(unsigned i=0;i<8;i++) {
            unsigned d;
            if(record[i]>='0' && record[i]<='9') d=(unsigned)(record[i]-'0');
            else if(record[i]>='A' && record[i]<='F') d=(unsigned)(record[i]-'A'+10);
            else goto fail;
            value=(value<<4)|d;
        }
        if(value!=previous+1U || value==0) goto fail;
        previous=value;
        if(previous>SESSION_MAX_BOOTS) goto fail;
    }
    if(previous>=SESSION_MAX_BOOTS) goto fail;
    uint32_t next=previous+1U;
    if(snprintf(record,sizeof record,"%08lX\n",(unsigned long)next)!=9) goto fail;
    result=f_write(&file,record,9,&count);
    if(result!=FR_OK || count!=9) goto fail;
    if(f_sync(&file)!=FR_OK) goto fail;
    if(f_close(&file)!=FR_OK) return 0;
    *session=next; return 1;
fail:
    (void)f_close(&file); return 0;
}
