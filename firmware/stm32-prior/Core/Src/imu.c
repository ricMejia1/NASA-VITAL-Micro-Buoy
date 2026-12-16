#include <math.h>
#include "imu.h"

enum {
    REG_ID = 0x0000,
    REG_MODE = 0x0005,
    REG_ACCEL_RANGE = 0x0006,
    REG_GYRO_RANGE = 0x0007,
    REG_ACCEL = 0x0010,
    REG_MAG = 0x0016,
    NORMAL_MODE = 2,
    ACCEL_2G = 0,
    GYRO_250DPS = 1,
    TIMEOUT_MS = 25
};

#define STANDARD_GRAVITY 9.80665f
#define RAD_TO_DEG 57.295779513f

static I2C_HandleTypeDef *i2c;
static uint8_t configured;
static IMU_Error lastError;

// Replace these with coefficients measured with the IMU mounted in the buoy.
// Use the uncorrected microtesla readings from USART2 for the ellipsoid fit.
static const IMU_Vector magBias = {0.0f, 0.0f, 0.0f};
static const float magCorrection[3][3] = {
    {1.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f},
    {0.0f, 0.0f, 1.0f}
};

static HAL_StatusTypeDef failure(const char *operation, uint16_t reg,
                                  HAL_StatusTypeDef status, uint32_t error)
{
    lastError = (IMU_Error){operation, reg, status, error};
    return status;
}

IMU_Error IMU_LastError(void)
{
    return lastError;
}

static HAL_StatusTypeDef readRegisters(uint16_t reg, uint8_t *data, uint16_t size)
{
    uint8_t address[] = {(uint8_t)reg, (uint8_t)(reg >> 8)};
    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(i2c, IMU_ADDRESS << 1,
                                                       address, sizeof(address), TIMEOUT_MS);
    if (status != HAL_OK)
        return failure("register select", reg, status, HAL_I2C_GetError(i2c));

    // The module requires a STOP and time to prepare its reply. No I2C CRC.
    HAL_Delay(10);
    status = HAL_I2C_Master_Receive(i2c, IMU_ADDRESS << 1, data, size, TIMEOUT_MS);
    if (status != HAL_OK)
        return failure("register read", reg, status, HAL_I2C_GetError(i2c));
    return HAL_OK;
}

static uint16_t unsignedWord(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | (uint16_t)bytes[1] << 8);
}

static int16_t signedWord(const uint8_t *bytes)
{
    return (int16_t)unsignedWord(bytes); // Two's complement on STM32 and host GCC.
}

static int32_t signedDword(const uint8_t *bytes)
{
    return (int32_t)((uint32_t)unsignedWord(bytes) |
                     ((uint32_t)unsignedWord(bytes + 2) << 16));
}

static HAL_StatusTypeDef configure(uint16_t reg, uint16_t value)
{
    uint8_t frame[] = {(uint8_t)reg, (uint8_t)(reg >> 8),
                       (uint8_t)value, (uint8_t)(value >> 8)};
    HAL_StatusTypeDef status = HAL_I2C_Master_Transmit(i2c, IMU_ADDRESS << 1,
                                                       frame, sizeof(frame), TIMEOUT_MS);
    if (status != HAL_OK)
        return failure("configuration write", reg, status, HAL_I2C_GetError(i2c));

    HAL_Delay(10);
    uint8_t readback[2];
    status = readRegisters(reg, readback, sizeof(readback));
    if (status != HAL_OK)
        return status;
    if (unsignedWord(readback) != value)
        return failure("configuration readback mismatch", reg, HAL_ERROR, 0);
    return HAL_OK;
}

HAL_StatusTypeDef IMU_Init(I2C_HandleTypeDef *bus)
{
    i2c = bus;
    configured = 0;
    uint8_t id[4];
    HAL_StatusTypeDef status = readRegisters(REG_ID, id, sizeof(id));
    if (status != HAL_OK)
        return status;
    if (unsignedWord(id) != 0x3343 || unsignedWord(id + 2) != 0x0010)
        return failure("VID/PID mismatch", REG_ID, HAL_ERROR, 0);

    status = configure(REG_MODE, NORMAL_MODE);
    if (status == HAL_OK)
        status = configure(REG_ACCEL_RANGE, ACCEL_2G);
    if (status == HAL_OK)
        status = configure(REG_GYRO_RANGE, GYRO_250DPS);
    configured = (status == HAL_OK);
    return status;
}

static float dot(IMU_Vector a, IMU_Vector b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static IMU_Vector cross(IMU_Vector a, IMU_Vector b)
{
    return (IMU_Vector){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
                        a.x * b.y - a.y * b.x};
}

static void estimateOrientation(IMU_Data *data)
{
    IMU_Vector a = data->accel;
    float magnitude = sqrtf(dot(a, a));
    float yz = hypotf(a.y, a.z);
    // Rotation about X and heading about vertical become ill-conditioned
    // when +X is nearly vertical. Dynamic acceleration can also bias tilt.
    if (!data->accelValid || magnitude < 0.8f * STANDARD_GRAVITY ||
        magnitude > 1.2f * STANDARD_GRAVITY || yz < 0.05f * magnitude)
        return;

    // Native module frame, front side up is -Z specific force at rest.
    data->roll = atan2f(-a.y, -a.z) * RAD_TO_DEG;
    data->pitch = atan2f(a.x, yz) * RAD_TO_DEG;
    data->tiltValid = 1;

    if (!data->magValid)
        return;

    IMU_Vector centered = {data->mag.x - magBias.x, data->mag.y - magBias.y,
                           data->mag.z - magBias.z};
    IMU_Vector mag = {
        dot(centered, (IMU_Vector){magCorrection[0][0], magCorrection[0][1], magCorrection[0][2]}),
        dot(centered, (IMU_Vector){magCorrection[1][0], magCorrection[1][1], magCorrection[1][2]}),
        dot(centered, (IMU_Vector){magCorrection[2][0], magCorrection[2][1], magCorrection[2][2]})
    };
    float strength = sqrtf(dot(mag, mag));
    IMU_Vector up = {a.x / magnitude, a.y / magnitude, a.z / magnitude};
    float vertical = dot(mag, up);
    IMU_Vector north = {mag.x - vertical * up.x, mag.y - vertical * up.y, mag.z - vertical * up.z};
    if (strength < 10.0f || strength > 120.0f || dot(north, north) < 9.0f)
        return;

    IMU_Vector east = cross(north, up);
    float heading = atan2f(east.x, north.x) * RAD_TO_DEG;
    if (heading < 0.0f)
        heading += 360.0f;
    // Quantize at the output precision so rounding cannot emit 360.00.
    data->heading = (float)((unsigned)lroundf(heading * 100.0f) % 36000U) / 100.0f;
    data->headingValid = 1;
}

HAL_StatusTypeDef IMU_Read(IMU_Data *data)
{
    *data = (IMU_Data){0};
    if (!configured)
        return HAL_ERROR; // Preserve the initialization failure.

    // Detect a module reset before applying the configured sensitivity.
    uint8_t settings[6];
    HAL_StatusTypeDef status = readRegisters(REG_MODE, settings, sizeof(settings));
    if (status != HAL_OK)
        return status;
    if (unsignedWord(settings) != NORMAL_MODE || unsignedWord(settings + 2) != ACCEL_2G ||
        unsignedWord(settings + 4) != GYRO_250DPS)
        return failure("mode/range changed; reinitialize IMU", REG_MODE, HAL_ERROR, 0);

    uint8_t bytes[12];
    HAL_StatusTypeDef motion = readRegisters(REG_ACCEL, bytes, sizeof(bytes));
    if (motion == HAL_OK)
    {
        const float accelScale = 2.0f * STANDARD_GRAVITY / 32768.0f;
        const float gyroScale = 250.0f / 32768.0f;
        data->accel = (IMU_Vector){signedWord(bytes) * accelScale,
                                  signedWord(bytes + 2) * accelScale,
                                  signedWord(bytes + 4) * accelScale};
        data->gyro = (IMU_Vector){signedWord(bytes + 6) * gyroScale,
                                 signedWord(bytes + 8) * gyroScale,
                                 signedWord(bytes + 10) * gyroScale};
        data->accelValid = 1;
        data->gyroValid = 1;
    }

    HAL_StatusTypeDef mag = readRegisters(REG_MAG, bytes, sizeof(bytes));
    if (mag == HAL_OK)
    {
        data->mag = (IMU_Vector){signedDword(bytes) * 0.01f,
                                signedDword(bytes + 4) * 0.01f,
                                signedDword(bytes + 8) * 0.01f};
        data->magValid = 1;
    }
    estimateOrientation(data);
    return mag != HAL_OK ? mag : motion;
}
