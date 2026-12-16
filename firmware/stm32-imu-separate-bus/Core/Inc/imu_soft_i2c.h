#ifndef IMU_SOFT_I2C_H
#define IMU_SOFT_I2C_H
#include "stm32f4xx_hal.h"
void IMU_Bus_Init(void);
HAL_StatusTypeDef IMU_Bus_Transmit(uint8_t address, const uint8_t *data, uint16_t size);
HAL_StatusTypeDef IMU_Bus_Receive(uint8_t address, uint8_t *data, uint16_t size);
uint32_t IMU_Bus_Error(void);
#endif
