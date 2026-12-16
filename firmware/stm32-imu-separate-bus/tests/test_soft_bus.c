#include "imu_soft_i2c.h"
#include <assert.h>
#include <stdio.h>
static unsigned tick, scl_stuck, scl, sda;
static int samples[64], count, pos;
void HAL_GPIO_WritePin(void* g,uint16_t pin,GPIO_PinState v) { (void)g; if(pin&GPIO_PIN_10)scl=v; if(pin&GPIO_PIN_12)sda=v; }
GPIO_PinState HAL_GPIO_ReadPin(void* g,uint16_t pin) { (void)g; if(pin==GPIO_PIN_10)return scl_stuck?GPIO_PIN_RESET:(GPIO_PinState)scl; assert(pos<count); return (GPIO_PinState)samples[pos++]; }
void HAL_GPIO_Init(void* g,GPIO_InitTypeDef* c) {(void)g;assert(c->Mode==GPIO_MODE_OUTPUT_OD);}
uint32_t HAL_GetTick(void){return tick++;}
void HAL_Delay(uint32_t x){tick+=x;}
static void reset(void){tick=scl_stuck=pos=count=0;IMU_Bus_Init();}
static void sample(int x){samples[count++]=x;}
int main(void){
 uint8_t data[2]={0x12,0x34}, out=0;
 reset();sample(1);sample(0);sample(0);sample(0);assert(IMU_Bus_Transmit(0x4a,data,2)==HAL_OK);assert(pos==count && scl && sda);
 reset();sample(1);sample(1);assert(IMU_Bus_Transmit(0x4a,data,2)==HAL_ERROR);assert(IMU_Bus_Error()==1 && scl && sda);
 reset();sample(0);assert(IMU_Bus_Transmit(0x4a,data,2)==HAL_ERROR);assert(IMU_Bus_Error()==3 && scl && sda);
 reset();scl_stuck=1;assert(IMU_Bus_Transmit(0x4a,data,2)==HAL_ERROR);assert(IMU_Bus_Error()==2 && tick<100);
 reset();sample(1);sample(0);int bits[]={1,0,1,0,0,1,0,1};for(unsigned i=0;i<8;i++)sample(bits[i]);assert(IMU_Bus_Receive(0x4a,&out,1)==HAL_OK);assert(out==0xa5 && scl && sda);
 puts("Software I2C: success, NACK, stuck SDA/SCL, receive passed");return 0;
}
