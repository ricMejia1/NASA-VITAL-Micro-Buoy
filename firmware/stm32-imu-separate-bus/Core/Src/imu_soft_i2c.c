#include "imu_soft_i2c.h"

/* CN7 pin 1 = PC10 SCL; CN7 pin 3 = PC12 SDA. Open drain only. */
#define SCL GPIO_PIN_10
#define SDA GPIO_PIN_12
static uint32_t bus_error;
static void level(uint16_t pin, GPIO_PinState value) { HAL_GPIO_WritePin(GPIOC, pin, value); }
static void pause_bus(void) { HAL_Delay(1); }
static int high_clock(void) {
    level(SCL, GPIO_PIN_SET);
    uint32_t start = HAL_GetTick();
    while (HAL_GPIO_ReadPin(GPIOC, SCL) != GPIO_PIN_SET) {
        if ((uint32_t)(HAL_GetTick()-start) >= 10U) { bus_error = 2; return 0; }
    }
    pause_bus();
    return 1;
}
void IMU_Bus_Init(void) {
    __HAL_RCC_GPIOC_CLK_ENABLE();
    level(SCL | SDA, GPIO_PIN_SET);
    GPIO_InitTypeDef cfg = {0};
    cfg.Pin = SCL | SDA; cfg.Mode = GPIO_MODE_OUTPUT_OD;
    cfg.Pull = GPIO_PULLUP; cfg.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &cfg);
}
static void stop_bus(void) {
    level(SDA, GPIO_PIN_RESET); pause_bus();
    (void)high_clock(); level(SDA, GPIO_PIN_SET); pause_bus();
    level(SCL, GPIO_PIN_SET);
}
static int start_bus(void) {
    level(SDA, GPIO_PIN_SET); if (!high_clock()) return 0;
    if (HAL_GPIO_ReadPin(GPIOC, SDA) != GPIO_PIN_SET) {bus_error = 3; return 0;}
    level(SDA, GPIO_PIN_RESET); pause_bus(); level(SCL, GPIO_PIN_RESET); return 1;
}
static int write_byte(uint8_t byte) {
    for (unsigned i=0; i<8; ++i) {
        level(SDA, (byte & 0x80U) ? GPIO_PIN_SET : GPIO_PIN_RESET); pause_bus();
        if (!high_clock()) return 0;
        level(SCL, GPIO_PIN_RESET); byte <<= 1;
    }
    level(SDA, GPIO_PIN_SET); pause_bus(); if (!high_clock()) return 0;
    int ack = HAL_GPIO_ReadPin(GPIOC, SDA) == GPIO_PIN_RESET;
    level(SCL, GPIO_PIN_RESET); if (!ack) bus_error=1;
    return ack;
}
static int read_byte(uint8_t *value, int ack) {
    uint8_t result=0; level(SDA, GPIO_PIN_SET);
    for (unsigned i=0; i<8; ++i) {
        pause_bus(); if (!high_clock()) return 0;
        result=(uint8_t)((result << 1) | (HAL_GPIO_ReadPin(GPIOC, SDA) == GPIO_PIN_SET));
        level(SCL, GPIO_PIN_RESET);
    }
    level(SDA, ack ? GPIO_PIN_RESET : GPIO_PIN_SET); pause_bus();
    if (!high_clock()) return 0;
    level(SCL, GPIO_PIN_RESET); level(SDA, GPIO_PIN_SET); *value=result; return 1;
}
HAL_StatusTypeDef IMU_Bus_Transmit(uint8_t address, const uint8_t *data, uint16_t size) {
    bus_error=0; int ok=start_bus();
    if (ok) ok=write_byte((uint8_t)(address << 1));
    for (uint16_t i=0; ok && i<size; ++i) ok=write_byte(data[i]);
    stop_bus(); return ok ? HAL_OK : HAL_ERROR;
}
HAL_StatusTypeDef IMU_Bus_Receive(uint8_t address, uint8_t *data, uint16_t size) {
    bus_error=0; int ok=start_bus();
    if (ok) ok=write_byte((uint8_t)((address << 1) | 1U));
    for (uint16_t i=0; ok && i<size; ++i) ok=read_byte(&data[i], i+1U<size);
    stop_bus(); return ok ? HAL_OK : HAL_ERROR;
}
uint32_t IMU_Bus_Error(void) { return bus_error; }
