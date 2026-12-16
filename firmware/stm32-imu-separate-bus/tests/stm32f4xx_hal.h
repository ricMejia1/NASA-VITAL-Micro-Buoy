#ifndef MOCK_HAL_H
#define MOCK_HAL_H
#include <stdint.h>
typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef struct { uint32_t Pin, Mode, Pull, Speed; } GPIO_InitTypeDef;
#define GPIO_PIN_10 (1U<<10)
#define GPIO_PIN_12 (1U<<12)
#define GPIO_MODE_OUTPUT_OD 1
#define GPIO_PULLUP 1
#define GPIO_SPEED_FREQ_LOW 0
#define GPIOC ((void*)1)
#define __HAL_RCC_GPIOC_CLK_ENABLE() ((void)0)
void HAL_GPIO_WritePin(void*,uint16_t,GPIO_PinState);
GPIO_PinState HAL_GPIO_ReadPin(void*,uint16_t);
void HAL_GPIO_Init(void*,GPIO_InitTypeDef*);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t);
#endif
