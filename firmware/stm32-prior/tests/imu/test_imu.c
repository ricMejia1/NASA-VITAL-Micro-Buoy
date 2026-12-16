#include "imu.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint8_t registers[0x1C][2];
static unsigned selected;
static unsigned failRegister = 0xFFFF;
static unsigned delaySinceSelect;
static unsigned configWrites;

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *bus, uint16_t slave,
                                           uint8_t *bytes, uint16_t len, uint32_t timeout)
{
    assert(bus && slave == 0x94 && timeout == 25);
    assert(len == 2 || len == 4);
    selected = bytes[0] | (unsigned)bytes[1] << 8;
    delaySinceSelect = 0;
    if (len == 4)
    {
        assert(selected >= 5 && selected <= 7);
        memcpy(registers[selected], bytes + 2, 2);
        configWrites++;
    }
    return HAL_OK;
}

HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *bus, uint16_t slave,
                                          uint8_t *bytes, uint16_t len, uint32_t timeout)
{
    assert(bus && slave == 0x94 && timeout == 25 && delaySinceSelect == 10);
    assert(len % 2 == 0 && selected + len / 2 <= sizeof(registers) / sizeof(registers[0]));
    if (selected == failRegister)
    {
        bus->error = 4;
        return HAL_TIMEOUT;
    }
    memcpy(bytes, registers[selected], len);
    return HAL_OK;
}

uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *bus)
{
    return bus->error;
}

void HAL_Delay(uint32_t ms)
{
    delaySinceSelect += ms;
}

static void setWord(unsigned reg, uint16_t value)
{
    registers[reg][0] = (uint8_t)value;
    registers[reg][1] = (uint8_t)(value >> 8);
}

static void setMag(int32_t x, int32_t y, int32_t z)
{
    const int32_t raw[] = {x, y, z};
    for (unsigned i = 0; i < 3; ++i)
    {
        setWord(0x16 + 2 * i, (uint16_t)raw[i]);
        setWord(0x17 + 2 * i, (uint16_t)((uint32_t)raw[i] >> 16));
    }
}

static void near(float value, float expected)
{
    assert(fabsf(value - expected) < 0.03f);
}

int main(void)
{
    I2C_HandleTypeDef bus = {0};
    IMU_Data sample;

    assert(IMU_Init(&bus) == HAL_ERROR);
    assert(configWrites == 0);
    setWord(0, 0x3343);
    setWord(1, 0x0010);
    assert(IMU_Init(&bus) == HAL_OK && configWrites == 3);
    assert(registers[5][0] == 2 && registers[6][0] == 0 && registers[7][0] == 1);

    setWord(0x12, (uint16_t)-16384);
    setWord(0x13, (uint16_t)-16384);
    setWord(0x14, 8192);
    setWord(0x15, 32767);
    setMag(4000, -1, 3000);
    assert(IMU_Read(&sample) == HAL_OK && sample.tiltValid && sample.headingValid);
    near(sample.accel.z, -9.80665f);
    near(sample.gyro.x, -125.0f);
    near(sample.gyro.y, 62.5f);
    near(sample.gyro.z, 250.0f);
    near(sample.roll, 0.0f);
    near(sample.pitch, 0.0f);
    near(sample.heading, 0.01f);

    setMag(4000, 1, 3000);
    assert(IMU_Read(&sample) == HAL_OK && sample.headingValid);
    near(sample.heading, 359.99f);

    // +30 degree roll with an east-facing sensor and downward magnetic dip.
    setWord(0x11, (uint16_t)-8192);
    setWord(0x12, (uint16_t)-14189);
    setMag(0, -1964, 4598);
    assert(IMU_Read(&sample) == HAL_OK && sample.headingValid);
    near(sample.roll, 30.0f);
    near(sample.heading, 90.0f);
    near(sample.mag.y, -19.64f);

    setWord(0x10, 8192);
    setWord(0x11, 0);
    setMag(1964, 0, 4598);
    assert(IMU_Read(&sample) == HAL_OK && sample.headingValid);
    near(sample.pitch, 30.0f);
    near(sample.heading, 0.0f);

    failRegister = 0x16;
    assert(IMU_Read(&sample) == HAL_TIMEOUT && sample.tiltValid && !sample.headingValid);
    assert(IMU_LastError().reg == 0x16 && IMU_LastError().halError == 4);

    failRegister = 0x10;
    assert(IMU_Read(&sample) == HAL_TIMEOUT && !sample.accelValid && !sample.gyroValid);
    assert(sample.magValid && !sample.tiltValid && !sample.headingValid);

    failRegister = 0xFFFF;
    setWord(0x10, 0);
    setWord(0x12, 0);
    assert(IMU_Read(&sample) == HAL_OK && !sample.tiltValid && !sample.headingValid);

    setWord(0x12, (uint16_t)-16384);
    setMag(0, 0, 5000);
    assert(IMU_Read(&sample) == HAL_OK && sample.tiltValid && !sample.headingValid);

    setWord(6, 2);
    assert(IMU_Read(&sample) == HAL_ERROR && !sample.accelValid && !sample.headingValid);
    puts("SEN0696 host checks passed");
}
