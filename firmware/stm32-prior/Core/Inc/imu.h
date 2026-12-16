#ifndef BUOY_IMU_H
#define BUOY_IMU_H

#include "stm32f4xx_hal.h"

typedef struct {
    float x, y, z;
} IMU_Vector;

typedef struct {
    IMU_Vector accel, gyro, mag;
    float roll, pitch, heading;
    uint8_t accelValid, gyroValid, magValid, tiltValid, headingValid;
} IMU_Data;

typedef struct {
    const char *operation;
    uint16_t reg;
    HAL_StatusTypeDef status;
    uint32_t halError;
} IMU_Error;

#define IMU_ADDRESS 0x4AU

HAL_StatusTypeDef IMU_Init(I2C_HandleTypeDef *bus);
HAL_StatusTypeDef IMU_Read(IMU_Data *data);
IMU_Error IMU_LastError(void);

#endif
