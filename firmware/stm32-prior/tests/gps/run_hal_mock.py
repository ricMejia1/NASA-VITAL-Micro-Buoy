from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
s=(root/'Core/Src/main.c').read_text()
a=s.index('void HAL_UART_RxCpltCallback('); b=s.index('static int gps_position(',a)
actual=s[a:b]
prefix=r'''#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include "gps.h"
#include "gps_ring.h"
#define USART1 ((void*)1)
#define HAL_OK 0
#define HAL_ERROR 1
#define HAL_BUSY 2
#define HAL_UART_STATE_BUSY_RX 2
#define HAL_UART_STATE_READY 1
#define GPS_RAW_DEBUG 0
typedef struct { void *Instance; int RxState; } UART_HandleTypeDef;
static UART_HandleTypeDef gps_uart={USART1,HAL_UART_STATE_READY};
static uint8_t gps_byte; static volatile uint32_t gps_received,gps_uart_errors;
static volatile uint8_t gps_rearm_needed; static uint8_t gps_uart_ready=1;
static GPS_Ring gps_ring; static GPS_State gps; static int next_result=HAL_OK, calls; static uint32_t primask, tick;
static int HAL_UART_Receive_IT(UART_HandleTypeDef *u,uint8_t *p,int n) { (void)p;(void)n;calls++;if(next_result==HAL_OK)u->RxState=HAL_UART_STATE_BUSY_RX;return next_result; }
static uint32_t __get_PRIMASK(void){return primask;}
static void __disable_irq(void){primask=1;}
static void __enable_irq(void){primask=0;}
static uint32_t HAL_GetTick(void){return tick;}
'''
suffix=r'''
static void receive(uint8_t c,int result) { gps_byte=c;gps_uart.RxState=HAL_UART_STATE_READY;next_result=result;HAL_UART_RxCpltCallback(&gps_uart); }
int main(void) {
 GPS_Init(&gps); receive('A',HAL_OK); assert(gps_received==1 && !gps_rearm_needed && gps_uart.RxState==HAL_UART_STATE_BUSY_RX);
 gps_drain();assert(gps_ring.in==gps_ring.out);
 receive('B',HAL_BUSY);assert(gps_rearm_needed);next_result=HAL_BUSY;gps_drain();assert(gps_rearm_needed);
 next_result=HAL_ERROR;gps_drain();assert(gps_rearm_needed);
 next_result=HAL_OK;gps_drain();assert(!gps_rearm_needed && gps_uart.RxState==HAL_UART_STATE_BUSY_RX);
 HAL_UART_ErrorCallback(&gps_uart);assert(gps_uart_errors==1 && gps_rearm_needed);int before=calls;gps_drain();assert(!gps_rearm_needed && calls==before);
 gps_uart.RxState=HAL_UART_STATE_READY;HAL_UART_ErrorCallback(&gps_uart);next_result=HAL_ERROR;gps_drain();assert(gps_rearm_needed);next_result=HAL_OK;gps_drain();assert(!gps_rearm_needed);
 for(unsigned i=0;i<GPS_RING_SIZE+5;i++) { receive('x',HAL_OK); }
 assert(gps_ring.dropped>0);gps_drain();assert(gps_ring.in==gps_ring.out && !gps.fix);
 const char *body="GPRMC,123519,A,4807.038,N,01131.000,E,0,0,230326,,,A";
 unsigned sum=0;for(const char *p=body;*p;p++)sum^=(unsigned char)*p;
 char sentence[128];snprintf(sentence,sizeof sentence,"$%s*%02X\r\n",body,sum);
 for(const char *p=sentence;*p;p++)receive((uint8_t)*p,HAL_OK);
 gps_drain();assert(GPS_HasFix(&gps,tick) && gps_ring.in==gps_ring.out && gps_received>GPS_RING_SIZE);
 primask=1;gps_rearm_needed=1;gps_uart.RxState=HAL_UART_STATE_READY;next_result=HAL_OK;gps_drain();assert(primask==1);
 puts("HAL callback mock scenarios passed: 8"); return 0;
}
'''
out=root/'tests/gps/generated_hal_harness.c';out.write_text(prefix+actual+suffix)
exe=root/'tests/gps/test_hal_mock.exe'
cmd=['C:/MinGW/bin/gcc.exe','-std=c11','-Wall','-Wextra','-Werror','-I',str(root/'Core/Inc'),str(root/'Core/Src/gps.c'),str(out),'-o',str(exe)]
subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
