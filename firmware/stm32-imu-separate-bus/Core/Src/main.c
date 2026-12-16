/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "gps.h"
#include "gps_ring.h"
#include "session.h"
#define GPS_RAW_DEBUG 0
#include "buoy_log.h"
#include "imu.h"
#include "imu_soft_i2c.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/

/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

I2C_HandleTypeDef hi2c1;

SPI_HandleTypeDef hspi1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
#define SAMPLE_INTERVAL_MS 5000U
#define PACKET_SIZE 160
#define LORA_HEADER_BYTES 4U
#define LORA_MAX_RADIO_BYTES 240U
#define VITAL_MAX_JSON_BYTES (LORA_MAX_RADIO_BYTES - LORA_HEADER_BYTES)
#define VITAL_JSON_SIZE (VITAL_MAX_JSON_BYTES + 1U)
#define SHT31_ADDR (0x44 << 1)
#define DS3231_ADDR (0x68 << 1)
#define LORA_REG_VERSION 0x42U
static uint8_t loraReady = 0;

typedef struct
{
    uint32_t sampleNumber;
    uint32_t timestamp;
    float waterTemp;
    float airTemp;
    float battVolt;
    float solarPower;
    float latitude;
    float longitude;
} BuoyData;

static BuoyData currentData = {0};
static char packet[PACKET_SIZE];
static UART_HandleTypeDef gps_uart;
static uint8_t gps_byte;
static volatile uint32_t gps_received;
static GPS_Ring gps_ring;
static volatile uint32_t gps_uart_errors;
static volatile uint8_t gps_rearm_needed;
static uint8_t gps_uart_ready;
static GPS_State gps;
static uint32_t telemetry_session;
static uint8_t telemetry_session_valid;


/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

void ReadSensors(BuoyData *data)
{
    data->waterTemp = 55.0f + (rand() % 251) / 10.0f;
    data->airTemp = 85.0f + (rand() % 251) / 10.0f;
    data->battVolt = 2.7f + (rand() % 161) / 100.0f;
    data->solarPower = 1.0f + (rand() % 151) / 100.0f;

    data->latitude = 25.940f + (rand() % 301) / 10000.0f;
    data->longitude = -97.160f + (rand() % 301) / 10000.0f;
}

void CreatePacket(const BuoyData *data, char *buffer, size_t size)
{
    snprintf(
        buffer,
        size,
        "Transmitting: %lu,%lu,%.1f,%.1f,%.2f,%.2f,%.6f,%.6f\r\n",
        (unsigned long)data->sampleNumber,
        (unsigned long)data->timestamp,
        data->waterTemp,
        data->airTemp,
        data->battVolt,
        data->solarPower,
        data->latitude,
        data->longitude
    );
}

void SendPacket(const char *buffer)
{
    HAL_UART_Transmit(
        &huart2,
        (uint8_t *)buffer,
        (uint16_t)strlen(buffer),
        1000
    );
}

static void OneWire_Init(void)
{
    // Enable the Cortex-M4 cycle counter
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    // Release the open-drain data line
    GPIOB->BSRR = GPIO_PIN_5;
}

static void OneWire_DelayUs(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000U);

    while ((uint32_t)(DWT->CYCCNT - start) < ticks)
    {
    }
}

static void OneWire_Low(void)
{
    GPIOB->BSRR = ((uint32_t)GPIO_PIN_5 << 16U);
}

static void OneWire_Release(void)
{
    GPIOB->BSRR = GPIO_PIN_5;
}

static uint8_t OneWire_ReadPin(void)
{
    return (GPIOB->IDR & GPIO_PIN_5) ? 1U : 0U;
}

/* Returns 1 if a sensor responds */
static uint8_t OneWire_Reset(void)
{
    OneWire_Low();
    OneWire_DelayUs(480);

    uint32_t irqState = __get_PRIMASK();
    __disable_irq();

    OneWire_Release();
    OneWire_DelayUs(65);

    uint8_t present = !OneWire_ReadPin();

    if (irqState == 0U)
        __enable_irq();

    OneWire_DelayUs(410);

    return present;
}

static void OneWire_WriteBit(uint8_t bit)
{
    uint32_t irqState = __get_PRIMASK();
    __disable_irq();

    OneWire_Low();

    if (bit)
    {
        OneWire_DelayUs(6);
        OneWire_Release();
        OneWire_DelayUs(64);
    }
    else
    {
        OneWire_DelayUs(60);
        OneWire_Release();
        OneWire_DelayUs(10);
    }

    if (irqState == 0U)
        __enable_irq();
}

static uint8_t OneWire_ReadBit(void)
{
    uint32_t irqState = __get_PRIMASK();
    __disable_irq();

    OneWire_Low();
    OneWire_DelayUs(2);

    OneWire_Release();
    OneWire_DelayUs(6);

    uint8_t bit = OneWire_ReadPin();

    OneWire_DelayUs(55);

    if (irqState == 0U)
        __enable_irq();

    return bit;
}

static void OneWire_WriteByte(uint8_t value)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        OneWire_WriteBit(value & 0x01U);
        value >>= 1;
    }
}

static uint8_t OneWire_ReadByte(void)
{
    uint8_t value = 0;

    for (uint8_t i = 0; i < 8; i++)
    {
        value |= (uint8_t)(OneWire_ReadBit() << i);
    }

    return value;
}

/* DS18B20 scratchpad CRC-8 */
static uint8_t DS18B20_CRC8(
    const uint8_t *data,
    uint8_t length)
{
    uint8_t crc = 0;

    for (uint8_t i = 0; i < length; i++)
    {
        uint8_t value = data[i];

        for (uint8_t bit = 0; bit < 8; bit++)
        {
            uint8_t mix = (crc ^ value) & 0x01U;

            crc >>= 1;

            if (mix)
                crc ^= 0x8CU;

            value >>= 1;
        }
    }

    return crc;
}

/* Returns 1 on success, 0 on failure */

static uint8_t DS18B20_ReadTempF(float *temperatureF)
{
    uint8_t scratchpad[9];

    // Check if the data line is HIGH when idle
    OneWire_Release();
    OneWire_DelayUs(100);

    if (!OneWire_ReadPin())
    {
        SendPacket("DS18B20: DATA LINE STUCK LOW\r\n");
        return 0;
    }

    // First reset - check for sensor presence
    if (!OneWire_Reset())
    {
        SendPacket("DS18B20: FIRST RESET FAILED\r\n");
        return 0;
    }

    // Address the only sensor
    OneWire_WriteByte(0xCC);

    // Start temperature conversion
    OneWire_WriteByte(0x44);

    HAL_Delay(750);

    // Second reset
    if (!OneWire_Reset())
    {
        SendPacket("DS18B20: SECOND RESET FAILED\r\n");
        return 0;
    }

    OneWire_WriteByte(0xCC);
    OneWire_WriteByte(0xBE);

    // Read all 9 scratchpad bytes
    for (uint8_t i = 0; i < 9; i++)
    {
        scratchpad[i] = OneWire_ReadByte();
    }

    // Check CRC
    if (DS18B20_CRC8(scratchpad, 8) != scratchpad[8])
    {
        SendPacket("DS18B20: CRC FAILED\r\n");
        return 0;
    }

    // Convert raw data to Celsius
    int16_t rawTemp = (int16_t)(
        (uint16_t)scratchpad[0] |
        ((uint16_t)scratchpad[1] << 8)
    );

    float temperatureC = (float)rawTemp / 16.0f;

    // Convert Celsius to Fahrenheit
    *temperatureF = temperatureC * 1.8f + 32.0f;

    return 1;
}


/* =====================================================
   SHT31 - Air Temperature and Humidity
   I2C1: PB8 = SCL, PB9 = SDA
   ===================================================== */

// Calculate SHT31 CRC for a two-byte measurement
static uint8_t SHT31_CheckCRC(const uint8_t *data)
{
    uint8_t crc = 0xFF;

    for (int i = 0; i < 2; i++)
    {
        crc ^= data[i];

        for (int j = 0; j < 8; j++)
        {
            if (crc & 0x80)
            {
                crc = (uint8_t)((crc << 1) ^ 0x31);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
        }
    }

    return crc;
}


// Read SHT31 temperature and humidity
static HAL_StatusTypeDef SHT31_Read(
    float *temperatureF,
    float *humidityRH)
{
    uint8_t command[2] = {0x24, 0x00};
    uint8_t received[6];

    // Start a single temperature/humidity measurement
    if (HAL_I2C_Master_Transmit(
            &hi2c1,
            SHT31_ADDR,
            command,
            2,
            100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    // Allow the sensor to complete its measurement
    HAL_Delay(20);

    // Receive temperature, humidity, and CRC data
    if (HAL_I2C_Master_Receive(
            &hi2c1,
            SHT31_ADDR,
            received,
            6,
            100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    // Verify both sensor measurements
    if (SHT31_CheckCRC(&received[0]) != received[2] ||
        SHT31_CheckCRC(&received[3]) != received[5])
    {
        return HAL_ERROR;
    }

    // Convert two temperature bytes into one number
    uint16_t rawTemp =
        ((uint16_t)received[0] << 8) |
        received[1];

    // Convert two humidity bytes into one number
    uint16_t rawHumidity =
        ((uint16_t)received[3] << 8) |
        received[4];

    // Temperature conversion
    float temperatureC =
        -45.0f + 175.0f *
        ((float)rawTemp / 65535.0f);

    *temperatureF =
        temperatureC * 1.8f + 32.0f;

    // Relative humidity conversion
    *humidityRH =
        100.0f *
        ((float)rawHumidity / 65535.0f);

    return HAL_OK;
}


/* =========================================
   DS3231 REAL-TIME CLOCK
   ========================================= */

// Convert BCD to decimal
static uint8_t RTC_BCDtoDEC(uint8_t value)
{
    return (value >> 4) * 10 + (value & 0x0F);
}


// Read current date and time from DS3231
static HAL_StatusTypeDef DS3231_ReadTime(
    char *timeString,
    size_t size)
{
    uint8_t rtcData[7];
    uint8_t status;

    // Read oscillator status flag
    if (HAL_I2C_Mem_Read(
            &hi2c1,
            DS3231_ADDR,
            0x0F,
            I2C_MEMADD_SIZE_8BIT,
            &status,
            1,
            100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    // Time may be invalid after oscillator stops
    if (status & 0x80)
    {
        return HAL_ERROR;
    }

    // Read seven date/time registers
    if (HAL_I2C_Mem_Read(
            &hi2c1,
            DS3231_ADDR,
            0x00,
            I2C_MEMADD_SIZE_8BIT,
            rtcData,
            7,
            100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    uint8_t seconds = RTC_BCDtoDEC(rtcData[0] & 0x7F);
    uint8_t minutes = RTC_BCDtoDEC(rtcData[1] & 0x7F);

    uint8_t hours;

    // Handle either 12-hour or 24-hour mode
    if (rtcData[2] & 0x40)
    {
        hours = RTC_BCDtoDEC(rtcData[2] & 0x1F);

        if (hours == 12)
        {
            hours = 0;
        }

        if (rtcData[2] & 0x20)
        {
            hours += 12;
        }
    }
    else
    {
        hours = RTC_BCDtoDEC(rtcData[2] & 0x3F);
    }

    uint8_t day = RTC_BCDtoDEC(rtcData[4] & 0x3F);
    uint8_t month = RTC_BCDtoDEC(rtcData[5] & 0x1F);
    uint16_t year = 2000 + RTC_BCDtoDEC(rtcData[6]);

    if (rtcData[5] & 0x80)
    {
        year += 100;
    }

    // Check basic date and time ranges
    if (seconds > 59 || minutes > 59 ||
        hours > 23 || day < 1 || day > 31 ||
        month < 1 || month > 12)
    {
        return HAL_ERROR;
    }

    snprintf(
        timeString,
        size,
        "%04u-%02u-%02u %02u:%02u:%02u",
        (unsigned int)year,
        (unsigned int)month,
        (unsigned int)day,
        (unsigned int)hours,
        (unsigned int)minutes,
        (unsigned int)seconds
    );

    return HAL_OK;
}


static uint8_t RTC_DECtoBCD(uint8_t value)
{
    return ((value / 10U) << 4) | (value % 10U);
}

static HAL_StatusTypeDef DS3231_SetTime(
    uint16_t year,
    uint8_t month,
    uint8_t day,
    uint8_t weekday,
    uint8_t hour,
    uint8_t minute,
    uint8_t second)
{
    if (year < 2000 || year > 2099 ||
        month < 1 || month > 12 ||
        day < 1 || day > 31 ||
        weekday < 1 || weekday > 7 ||
        hour > 23 || minute > 59 || second > 59)
    {
        return HAL_ERROR;
    }

    uint8_t data[7] = {
        RTC_DECtoBCD(second),
        RTC_DECtoBCD(minute),
        RTC_DECtoBCD(hour),
        RTC_DECtoBCD(weekday),
        RTC_DECtoBCD(day),
        RTC_DECtoBCD(month),
        RTC_DECtoBCD((uint8_t)(year - 2000))
    };

    // Write all seven time/date registers
    if (HAL_I2C_Mem_Write(
            &hi2c1,
            DS3231_ADDR,
            0x00,
            I2C_MEMADD_SIZE_8BIT,
            data,
            7,
            100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    uint8_t status;

    // Read the status register
    if (HAL_I2C_Mem_Read(
            &hi2c1,
            DS3231_ADDR,
            0x0F,
            I2C_MEMADD_SIZE_8BIT,
            &status,
            1,
            100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    // Clear oscillator-stop flag only
    status &= (uint8_t)~0x80U;

    return HAL_I2C_Mem_Write(
        &hi2c1,
        DS3231_ADDR,
        0x0F,
        I2C_MEMADD_SIZE_8BIT,
        &status,
        1,
        100);
}


/* =========================================
   RFM95W - Read SPI Register
   ========================================= */

static HAL_StatusTypeDef LoRa_ReadRegister(
    uint8_t reg,
    uint8_t *value)
{
    uint8_t txData[2] = {reg & 0x7F, 0x00};
    uint8_t rxData[2] = {0};

    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
    // Select LoRa module (CS LOW)
    HAL_GPIO_WritePin(
        LORA_CS_GPIO_Port,
        LORA_CS_Pin,
        GPIO_PIN_RESET
    );

    // Send register address and read response
    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(
        &hspi1,
        txData,
        rxData,
        2,
        100
    );

    // Deselect LoRa module (CS HIGH)
    HAL_GPIO_WritePin(
        LORA_CS_GPIO_Port,
        LORA_CS_Pin,
        GPIO_PIN_SET
    );

    if (status == HAL_OK)
    {
        *value = rxData[1];
    }

    return status;
}


/* =========================================
   RFM95W - Write SPI Register
   ========================================= */

static HAL_StatusTypeDef LoRa_WriteRegister(
    uint8_t reg,
    uint8_t value)
{
    uint8_t txData[2];

    // Set MSB to 1 to indicate a write
    txData[0] = reg | 0x80;
    txData[1] = value;

    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
    // Select LoRa module
    HAL_GPIO_WritePin(
        LORA_CS_GPIO_Port,
        LORA_CS_Pin,
        GPIO_PIN_RESET
    );

    // Send register address and value
    HAL_StatusTypeDef status =
        HAL_SPI_Transmit(
            &hspi1,
            txData,
            2,
            100
        );

    // Deselect LoRa module
    HAL_GPIO_WritePin(
        LORA_CS_GPIO_Port,
        LORA_CS_Pin,
        GPIO_PIN_SET
    );

    return status;
}


/* =========================================
   RFM95W - Initialize LoRa at 915 MHz
   ========================================= */

static HAL_StatusTypeDef LoRa_Init915(void)
{
    uint8_t version = 0;
    uint8_t mode = 0;

    if (LoRa_ReadRegister(0x42, &version) != HAL_OK ||
        version != 0x12)
        return HAL_ERROR;

    // Enter LoRa sleep mode
    if (LoRa_WriteRegister(0x01, 0x80) != HAL_OK)
        return HAL_ERROR;

    HAL_Delay(10);

    // Set frequency to 915 MHz
    // FRF = 0xE4C000
    if (LoRa_WriteRegister(0x06, 0xE4) != HAL_OK ||
        LoRa_WriteRegister(0x07, 0xC0) != HAL_OK ||
        LoRa_WriteRegister(0x08, 0x00) != HAL_OK)
        return HAL_ERROR;

    // PA_BOOST output, approximately 13 dBm
    if (LoRa_WriteRegister(0x09, 0x8B) != HAL_OK)
        return HAL_ERROR;

    // FIFO base addresses
    if (LoRa_WriteRegister(0x0E, 0x00) != HAL_OK ||
        LoRa_WriteRegister(0x0F, 0x00) != HAL_OK)
        return HAL_ERROR;

    // 125 kHz bandwidth, coding rate 4/5,
    // explicit header mode
    if (LoRa_WriteRegister(0x1D, 0x72) != HAL_OK)
        return HAL_ERROR;

    // Spreading factor 7, payload CRC enabled
    if (LoRa_WriteRegister(0x1E, 0x74) != HAL_OK)
        return HAL_ERROR;

    // Modem configuration 3
    if (LoRa_WriteRegister(0x26, 0x00) != HAL_OK)
        return HAL_ERROR;

    // Preamble: 8 symbols
    if (LoRa_WriteRegister(0x20, 0x00) != HAL_OK ||
        LoRa_WriteRegister(0x21, 0x08) != HAL_OK)
        return HAL_ERROR;

    // Private LoRa sync word
    if (LoRa_WriteRegister(0x39, 0x12) != HAL_OK)
        return HAL_ERROR;

    // Enter standby mode
    if (LoRa_WriteRegister(0x01, 0x81) != HAL_OK)
        return HAL_ERROR;

    // Verify the radio is in standby
    if (LoRa_ReadRegister(0x01, &mode) != HAL_OK)
        return HAL_ERROR;

    return (mode == 0x81) ? HAL_OK : HAL_ERROR;
}


/* =========================================
   RFM95W - Write data to FIFO
   ========================================= */

static HAL_StatusTypeDef LoRa_WriteFIFO(
    const uint8_t *data,
    uint8_t length)
{
    if (data == NULL || length == 0)
        return HAL_ERROR;

    uint8_t address = 0x80; // FIFO write address

    HAL_GPIO_WritePin(
        SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET
    );

    HAL_GPIO_WritePin(
        LORA_CS_GPIO_Port, LORA_CS_Pin, GPIO_PIN_RESET
    );

    HAL_StatusTypeDef status =
        HAL_SPI_Transmit(&hspi1, &address, 1, 100);

    if (status == HAL_OK)
    {
        status = HAL_SPI_Transmit(
            &hspi1, (uint8_t *)data, length, 200
        );
    }

    HAL_GPIO_WritePin(
        LORA_CS_GPIO_Port, LORA_CS_Pin, GPIO_PIN_SET
    );

    return status;
}


/* =========================================
   RFM95W - Send text message
   ========================================= */

static HAL_StatusTypeDef LoRa_SendText(const char *text, size_t textLength)
{
    if (text == NULL || textLength == 0 || textLength > VITAL_MAX_JSON_BYTES)
        return HAL_ERROR;

    uint8_t payload[LORA_MAX_RADIO_BYTES];

    // RadioHead-compatible 4-byte header
    payload[0] = 0xFF;  // Broadcast destination
    payload[1] = 0x01;  // Buoy sender ID
    payload[2] = 0x00;  // Packet ID
    payload[3] = 0x00;  // Flags

    memcpy(&payload[LORA_HEADER_BYTES], text, textLength);

    uint8_t totalLength =
        (uint8_t)(textLength + LORA_HEADER_BYTES);

    // Enter standby mode
    if (LoRa_WriteRegister(0x01, 0x81) != HAL_OK)
        return HAL_ERROR;

    // Clear interrupt flags
    if (LoRa_WriteRegister(0x12, 0xFF) != HAL_OK)
        return HAL_ERROR;

    // Set FIFO pointer to beginning
    if (LoRa_WriteRegister(0x0D, 0x00) != HAL_OK)
        return HAL_ERROR;

    // Load message into FIFO
    if (LoRa_WriteFIFO(payload, totalLength) != HAL_OK)
        return HAL_ERROR;

    // Set transmitted payload length
    if (LoRa_WriteRegister(0x22, totalLength) != HAL_OK)
        return HAL_ERROR;

    // Start radio transmission
    if (LoRa_WriteRegister(0x01, 0x83) != HAL_OK)
        return HAL_ERROR;

    uint32_t start = HAL_GetTick();

    // Wait for transmission to finish
    while ((HAL_GetTick() - start) < 2000U)
    {
        uint8_t irqFlags = 0;

        if (LoRa_ReadRegister(0x12, &irqFlags) != HAL_OK)
            break;

        if (irqFlags & 0x08)
        {
            // Clear TxDone and return to standby
            LoRa_WriteRegister(0x12, 0x08);
            LoRa_WriteRegister(0x01, 0x81);

            return HAL_OK;
        }

        HAL_Delay(1);
    }

    // Transmission did not complete in time
    LoRa_WriteRegister(0x01, 0x81);
    return HAL_TIMEOUT;
}



static void reportImuError(void)
{
    IMU_Error error = IMU_LastError();
    snprintf(packet, sizeof(packet), "IMU: %s failed at 0x%04X (HAL=%u, I2C=0x%lX)\r\n",
             error.operation, (unsigned)error.reg, (unsigned)error.status,
             (unsigned long)error.halError);
    SendPacket(packet);
}

static const char *jsonValue(const char *value)
{
    return value[0] != '\0' ? value : "null";
}

static void formatImu(const IMU_Data *imu, char values[9][10])
{
    const float readings[] = {imu->roll, imu->pitch, imu->heading,
        imu->accel.x, imu->accel.y, imu->accel.z, imu->gyro.x, imu->gyro.y, imu->gyro.z};
    const uint8_t valid[] = {imu->tiltValid, imu->tiltValid, imu->headingValid,
        imu->accelValid, imu->accelValid, imu->accelValid,
        imu->gyroValid, imu->gyroValid, imu->gyroValid};
    static const float low[] = {-180.0f, -90.0f, 0.0f, -10000.0f, -10000.0f, -10000.0f, -10000.0f, -10000.0f, -10000.0f};
    static const float high[] = {180.0f, 90.0f, 360.0f, 10000.0f, 10000.0f, 10000.0f, 10000.0f, 10000.0f, 10000.0f};
    for (unsigned i = 0; i < 9; ++i)
    {
        values[i][0] = '\0';
        if (valid[i] && isfinite(readings[i]) && readings[i] >= low[i] && readings[i] <= high[i])
        {
            // Roll and pitch use one decimal so the full VITAL packet fits.
            int decimals = i < 2U ? 1 : 2;
            int length = snprintf(values[i], sizeof(values[i]), "%.*f", decimals, (double)readings[i]);
            if (length < 0 || (size_t)length >= sizeof(values[i]))
                values[i][0] = '\0';
        }
    }
}

// PB7 is configured here; review CubeMX regeneration before use.
static void gps_uart_init(void) {
  GPIO_InitTypeDef io={0};
  __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_USART1_CLK_ENABLE();
  io.Pin=GPIO_PIN_7; io.Mode=GPIO_MODE_AF_PP; io.Pull=GPIO_NOPULL;
  io.Speed=GPIO_SPEED_FREQ_VERY_HIGH; io.Alternate=GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOB,&io);
  gps_uart.Instance=USART1; gps_uart.Init.BaudRate=9600;
  gps_uart.Init.WordLength=UART_WORDLENGTH_8B; gps_uart.Init.StopBits=UART_STOPBITS_1;
  gps_uart.Init.Parity=UART_PARITY_NONE; gps_uart.Init.Mode=UART_MODE_RX;
  gps_uart.Init.HwFlowCtl=UART_HWCONTROL_NONE; gps_uart.Init.OverSampling=UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&gps_uart)!=HAL_OK) {
    SendPacket("GPS: USART1 initialization failed; buoy continuing\r\n");
    return;
  }
  gps_uart_ready=1;
  /* Group 0 has no preemption bits; retain the existing effective priority 0. */
  HAL_NVIC_SetPriority(USART1_IRQn,0,0); HAL_NVIC_EnableIRQ(USART1_IRQn);
  if (HAL_UART_Receive_IT(&gps_uart,&gps_byte,1)!=HAL_OK) {
    gps_rearm_needed=1;
    SendPacket("GPS: receive start failed; buoy continuing\r\n");
  }
  else SendPacket("GPS: USART1 initialized, PB7, 9600 baud\r\n");
}
void USART1_IRQHandler(void) { HAL_UART_IRQHandler(&gps_uart); }
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart) {
  if (uart->Instance==USART1) {
    ++gps_received;
    GPS_RingPush(&gps_ring, gps_byte);
    if (HAL_UART_Receive_IT(&gps_uart,&gps_byte,1)!=HAL_OK) gps_rearm_needed=1;
  }
}
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart) {
  if (uart->Instance==USART1) { ++gps_uart_errors; gps_rearm_needed=1; }
}



/* Drain in the foreground; an overrun invalidates the partial sentence. */
static void gps_drain(void) {
  static uint32_t seen_dropped, seen_errors;
  uint32_t irq_state = __get_PRIMASK();
  __disable_irq();
  if (gps_uart_ready && gps_rearm_needed) {
    if (gps_uart.RxState == HAL_UART_STATE_BUSY_RX ||
        HAL_UART_Receive_IT(&gps_uart,&gps_byte,1)==HAL_OK) gps_rearm_needed=0;
  }
  if (!irq_state) __enable_irq();
  if (seen_dropped != gps_ring.dropped || seen_errors != gps_uart_errors) {
    seen_dropped = gps_ring.dropped; seen_errors = gps_uart_errors;
    irq_state = __get_PRIMASK(); __disable_irq(); gps_ring.out = gps_ring.in; if (!irq_state) __enable_irq();
    GPS_Invalidate(&gps);
  }
  uint8_t c;
  while (GPS_RingPop(&gps_ring, &c)) {
#if GPS_RAW_DEBUG
    if ((c=='\r' || c=='\n') && gps.collecting) {
      gps.line[gps.len]=0; SendPacket("GPS RAW: "); SendPacket(gps.line); SendPacket("\r\n");
    }
#endif
    GPS_Feed(&gps, (char)c, HAL_GetTick());
  }
  if (seen_dropped != gps_ring.dropped || seen_errors != gps_uart_errors) GPS_Invalidate(&gps);
}
static int gps_position(char *lat,size_t latSize,char *lon,size_t lonSize) {
  if (!GPS_HasFix(&gps,HAL_GetTick())) return 0;
  int a=snprintf(lat,latSize,"%.6f",gps.lat), b=snprintf(lon,lonSize,"%.6f",gps.lon);
  return a>0 && b>0 && (size_t)a<latSize && (size_t)b<lonSize;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
  srand(12345);

  SystemCoreClockUpdate();
  OneWire_Init();


  /* Scan the I2C bus for connected devices */

  SendPacket("Starting I2C scan...\r\n");

  for (uint8_t address = 0x08; address <= 0x77; address++)
  {
      if (HAL_I2C_IsDeviceReady(
              &hi2c1,
              (uint16_t)(address << 1),
              2,
              50) == HAL_OK)
      {
          snprintf(
              packet,
              sizeof(packet),
              "I2C Device Found: 0x%02X\r\n",
              address
          );

          SendPacket(packet);
      }
  }

  SendPacket("I2C scan complete\r\n");


  if (HAL_I2C_IsDeviceReady(
          &hi2c1,
          SHT31_ADDR,
          3,
          100) == HAL_OK)
  {
      SendPacket("SHT31: SENSOR DETECTED\r\n");
  }
  else
  {
      SendPacket("SHT31: NOT DETECTED\r\n");
  }

  // Deselect SPI devices
  HAL_GPIO_WritePin(LORA_CS_GPIO_Port, LORA_CS_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);

  // Reset RFM95W radio
  HAL_GPIO_WritePin(LORA_RST_GPIO_Port, LORA_RST_Pin, GPIO_PIN_RESET);
  HAL_Delay(10);
  HAL_GPIO_WritePin(LORA_RST_GPIO_Port, LORA_RST_Pin, GPIO_PIN_SET);
  HAL_Delay(10);

  SendPacket("LoRa: Reset complete\r\n");

  if (LoRa_Init915() == HAL_OK)
  {
      loraReady = 1;
      SendPacket("LoRa: 915 MHz initialized successfully\r\n");
  }
  else
  {
      loraReady = 0;
      SendPacket("LoRa: INITIALIZATION FAILED\r\n");
  }


  /* =========================================
     RFM95W - SPI Communication Test
     ========================================= */

  uint8_t loraVersion = 0;


  SendPacket("Starting LoRa SPI test...\r\n");

  for (int i = 0; i < 3; i++)
  {
      uint8_t version = 0;

      HAL_StatusTypeDef result =
          LoRa_ReadRegister(0x42, &version);

      snprintf(
          packet,
          sizeof(packet),
          "LoRa Test %d: Version=0x%02X, HAL=%d\r\n",
          i + 1,
          version,
          (int)result
      );

      SendPacket(packet);
      HAL_Delay(100);
  }


  // =====================================
  // TEMPORARY - SET DS3231 DATE AND TIME
  // =====================================
/*
  if (DS3231_SetTime(
          2026,  // Year
          11,    // Month
          29,    // Day
          1,     // Monday
          16,    // Hour (24-hour format)
          43,    // Minute
          0      // Second
      ) == HAL_OK)
  {
      SendPacket("DS3231: Time successfully set\r\n");
  }
  else
  {
      SendPacket("DS3231: Time setting failed\r\n");
  }
  */


  /* =====================================
     RFM95W - LoRa Mode Test
     ===================================== */

  // Enter FSK sleep mode first
  HAL_StatusTypeDef s1 =
      LoRa_WriteRegister(0x01, 0x00);

  HAL_Delay(10);

  // Enable LoRa mode while sleeping
  HAL_StatusTypeDef s2 =
      (s1 == HAL_OK)
          ? LoRa_WriteRegister(0x01, 0x80)
          : HAL_ERROR;

  HAL_Delay(10);

  // Enter LoRa standby mode
  HAL_StatusTypeDef s3 =
      (s2 == HAL_OK)
          ? LoRa_WriteRegister(0x01, 0x81)
          : HAL_ERROR;

  HAL_Delay(10);

  // Read back the operating mode
  uint8_t loraMode = 0;
  HAL_StatusTypeDef s4 =
      (s3 == HAL_OK)
          ? LoRa_ReadRegister(0x01, &loraMode)
          : HAL_ERROR;

  snprintf(
      packet,
      sizeof(packet),
      "LoRa Operating Mode: 0x%02X\r\n",
      loraMode
  );

  SendPacket(packet);

  if (s1 == HAL_OK &&
      s2 == HAL_OK &&
      s3 == HAL_OK &&
      s4 == HAL_OK &&
      loraMode == 0x81)
  {
      SendPacket("LoRa: STANDBY MODE SUCCESS\r\n");
  }
  else
  {
      SendPacket("LoRa: MODE CONFIGURATION FAILED\r\n");
  }


  IMU_Bus_Init();
  SendPacket("IMU: separate software I2C PC10/PC12\r\n");
  uint8_t imuReady = IMU_Init(&hi2c1) == HAL_OK;
  if (imuReady)
  {
      SendPacket("IMU: Detected at 0x4A (SEN0696)\r\n");
      SendPacket("IMU: Initialization successful (normal, +/-2 g, +/-250 deg/s)\r\n");
      IMU_Data initialIMU;
      if (IMU_Read(&initialIMU) != HAL_OK)
          reportImuError();
      if (initialIMU.accelValid)
          SendPacket("IMU: Accelerometer ready\r\n");
      if (initialIMU.gyroValid)
          SendPacket("IMU: Gyroscope ready\r\n");
      if (initialIMU.magValid)
          SendPacket("IMU: Magnetometer read successful; heading requires calibration\r\n");
  }
  else
  {
      reportImuError();
  }

  GPS_Init(&gps);
  gps_uart_init();
  BuoyLog_Start(SendPacket);
  telemetry_session_valid = BuoyLog_IsReady() && Session_Advance(&telemetry_session);
  if (telemetry_session_valid) {
      snprintf(packet,sizeof packet,"LoRa: session %08lX\r\n",(unsigned long)telemetry_session);
      SendPacket(packet);
  } else SendPacket("LoRa: session unavailable; main only, motion disabled\r\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

      uint32_t sampleStart = HAL_GetTick();
      gps_drain();

      float actualWaterTemp = 0.0f;
      float actualAirTemp = 0.0f;
      float actualHumidity = 0.0f;

      // Update sample information
      currentData.sampleNumber++;
      currentData.timestamp = HAL_GetTick();

      // Generate simulated battery, solar, GPS values
      ReadSensors(&currentData);

      // IMPORTANT: Clear simulated temperature values
      currentData.waterTemp = NAN;
      currentData.airTemp = NAN;

      // =====================================
      // DS18B20 - WATER TEMPERATURE
      // =====================================

      if (DS18B20_ReadTempF(&actualWaterTemp))
      {
          currentData.waterTemp = actualWaterTemp;
      }
      else
      {
          SendPacket(
              "WARNING: DS18B20 not responding\r\n"
          );
      }

      // =====================================
      // SHT31 - AIR TEMPERATURE & HUMIDITY
      // =====================================

      if (SHT31_Read(
              &actualAirTemp,
              &actualHumidity) == HAL_OK)
      {
          currentData.airTemp = actualAirTemp;

          // Display humidity separately for now
          snprintf(
              packet,
              sizeof(packet),
              "SHT31 Humidity: %.1f %%RH\r\n",
              actualHumidity
          );

          SendPacket(packet);
      }
      else
      {
          SendPacket(
              "WARNING: SHT31 not responding\r\n"
          );
      }


      // =====================================
      // DS3231 RTC DIAGNOSTIC
      // =====================================

      uint8_t rtcStatus = 0;

      if (HAL_I2C_Mem_Read(
              &hi2c1,
              DS3231_ADDR,
              0x0F,
              I2C_MEMADD_SIZE_8BIT,
              &rtcStatus,
              1,
              100) == HAL_OK)
      {
          snprintf(
              packet,
              sizeof(packet),
              "DS3231 Status: 0x%02X, OSF=%u\r\n",
              rtcStatus,
              (unsigned int)((rtcStatus >> 7) & 1U)
          );

          SendPacket(packet);
      }
      else
      {
          SendPacket("DS3231 ERROR: Cannot read status register\r\n");
      }

      char rtcTime[32] = {0};

      if (DS3231_ReadTime(rtcTime, sizeof(rtcTime)) == HAL_OK)
      {
          snprintf(packet, sizeof(packet), "RTC: %s\r\n", rtcTime);
          SendPacket(packet);
      }
      else
      {
          rtcTime[0] = '\0';
          SendPacket("WARNING: DS3231 time unavailable\r\n");
      }


      // =====================================
      // TRANSMIT ALL AVAILABLE DATA
      // =====================================

      // Always send packet, even if sensors fail
      CreatePacket(
          &currentData,
          packet,
          sizeof(packet)
      );

      SendPacket(packet);


      /* =====================================
         LoRa - VITAL Telemetry v1
         ===================================== */

      // Build JSON values for available sensor readings
      char waterJSON[24] = "null";
      char airJSON[24] = "null";
      char humidityJSON[24] = "null";

      // Water temperature: Fahrenheit to Celsius
      if (isfinite(currentData.waterTemp))
      {
          float waterC =
              (currentData.waterTemp - 32.0f) / 1.8f;

          if (isfinite(waterC) && waterC >= -55.0f && waterC <= 125.0f)
              snprintf(waterJSON, sizeof(waterJSON), "%.2f", (double)waterC);
      }

      // Air temperature and humidity (SHT31)
      if (isfinite(currentData.airTemp))
      {
          float airC =
              (currentData.airTemp - 32.0f) / 1.8f;

          if (isfinite(airC) && airC >= -45.0f && airC <= 125.0f)
              snprintf(airJSON, sizeof(airJSON), "%.2f", (double)airC);

          if (isfinite(actualHumidity) && actualHumidity >= 0.0f && actualHumidity <= 100.0f)
          {
              snprintf(
                  humidityJSON,
                  sizeof(humidityJSON),
                  "%.1f",
                  (double)actualHumidity
              );
          }
      }

      IMU_Data imu = {0};
      if (imuReady && IMU_Read(&imu) != HAL_OK)
          reportImuError();

      char imuValues[9][10];
      formatImu(&imu, imuValues);
      const char *imuCsv[9];
      for (unsigned i = 0; i < 9; ++i)
          imuCsv[i] = imuValues[i];

      snprintf(packet, sizeof(packet), "IMU: Roll=%s Pitch=%s Heading=%s deg\r\n",
               jsonValue(imuValues[0]), jsonValue(imuValues[1]), jsonValue(imuValues[2]));
      SendPacket(packet);
      snprintf(packet, sizeof(packet), "IMU: Accel X=%s Y=%s Z=%s m/s2\r\n",
               jsonValue(imuValues[3]), jsonValue(imuValues[4]), jsonValue(imuValues[5]));
      SendPacket(packet);
      snprintf(packet, sizeof(packet), "IMU: Gyro X=%s Y=%s Z=%s deg/s\r\n",
               jsonValue(imuValues[6]), jsonValue(imuValues[7]), jsonValue(imuValues[8]));
      SendPacket(packet);
      if (imu.magValid)
      {
          snprintf(packet, sizeof(packet), "IMU: Raw mag X=%.2f Y=%.2f Z=%.2f uT\r\n",
                   (double)imu.mag.x, (double)imu.mag.y, (double)imu.mag.z);
          SendPacket(packet);
      }

      gps_drain();
      char gpsLat[20] = "", gpsLon[20] = "";
      int gpsValid = gps_position(gpsLat, sizeof gpsLat, gpsLon, sizeof gpsLon);
      snprintf(packet, sizeof packet,
          "GPS: bytes=%lu valid=%lu checksum=%lu uart=%lu ring=%lu sentenceOverflow=%lu fix=%u\r\n",
          (unsigned long)gps_received, (unsigned long)gps.valid_nmea,
          (unsigned long)gps.checksum_errors, (unsigned long)gps_uart_errors,
          (unsigned long)gps_ring.dropped, (unsigned long)gps.sentence_overflows,
          (unsigned)gpsValid);
      SendPacket(packet);
      if (gps.ever_fix) { snprintf(packet,sizeof packet,"GPS: last fix age=%lu ms\r\n",(unsigned long)(HAL_GetTick()-gps.fix_tick)); SendPacket(packet); }
      else SendPacket("GPS: last fix age=unknown\r\n");
      if (gpsValid) {
          snprintf(packet,sizeof packet,"GPS: lat=%s lon=%s satellites=%s UTC=%s\r\n",gpsLat,gpsLon,
              GPS_HasSatellites(&gps,HAL_GetTick()) ? "available" : "unknown",
              GPS_HasUTC(&gps,HAL_GetTick()) ? gps.utc : "unknown");
          SendPacket(packet);
          if (GPS_HasSatellites(&gps,HAL_GetTick())) { snprintf(packet,sizeof packet,"GPS: satellites=%u\r\n",gps.sats); SendPacket(packet); }
      }


      // Create compact VITAL telemetry JSON
      char loraJSON[VITAL_JSON_SIZE];
      char gpsTimeJSON[24] = "null", gpsSatJSON[6] = "null";
      char sessionField[24] = "";
      if (telemetry_session_valid)
          snprintf(sessionField,sizeof sessionField,"\"sid\":\"%08lX\",",(unsigned long)telemetry_session);
      if (GPS_HasUTC(&gps, HAL_GetTick()))
          snprintf(gpsTimeJSON, sizeof gpsTimeJSON, "\"%s\"", gps.utc);
      if (GPS_HasSatellites(&gps, HAL_GetTick()))
          snprintf(gpsSatJSON, sizeof gpsSatJSON, "%u", gps.sats);

      int jsonLength = snprintf(
          loraJSON,
          sizeof(loraJSON),
          "{\"v\":%u,%s\"id\":\"BUOY-01\",%s"
          "\"n\":%lu,\"t\":%s,"
          "\"wt\":%s,\"at\":%s,\"rh\":%s,"
          "\"gf\":%s,\"lat\":%s,\"lon\":%s,\"sat\":%s,\"sd\":%u,\"lg\":%u,"
          "\"hd\":%s,\"rl\":%s,\"pt\":%s}",
          telemetry_session_valid ? 3U : 2U, telemetry_session_valid ? "\"k\":\"a\"," : "\"type\":\"main\"," , sessionField,
          (unsigned long)currentData.sampleNumber,
          gpsTimeJSON,
          waterJSON,
          airJSON,
          humidityJSON,
          gpsValid ? "1" : (gps.valid_nmea ? "0" : "null"), gpsValid ? gpsLat : "null", gpsValid ? gpsLon : "null", gpsSatJSON,
          BuoyLog_IsReady(),
          BuoyLog_LastSampleSaved(),
          jsonValue(imuValues[2]), jsonValue(imuValues[0]), jsonValue(imuValues[1])
      );

      // Verify the JSON fits in the buffer
      if (jsonLength < 0 ||
          (size_t)jsonLength >= sizeof(loraJSON))
      {
          SendPacket("LoRa: JSON packet too large\r\n");
      }
      else if (loraReady)
      {
          // Display outgoing JSON over USB for debugging
          SendPacket("LoRa JSON: ");
          SendPacket(loraJSON);
          SendPacket("\r\n");

          // Transmit wirelessly
          if (LoRa_SendText(loraJSON, (size_t)jsonLength) == HAL_OK)
          {
              SendPacket("LoRa: JSON TX complete\r\n");
          }
          else
          {
              SendPacket("LoRa: JSON TX failed\r\n");
          }
      }
      else
      {
          SendPacket("LoRa: Radio not initialized\r\n");
      }

      /* A separately identified motion frame carries the remaining six axes.
         The receiver matches device and sample number before combining it. */
      if (loraReady && telemetry_session_valid)
      {
          char motion[VITAL_JSON_SIZE];
          int motionLength = snprintf(motion, sizeof motion,
              "{\"v\":%u,%s\"id\":\"BUOY-01\",%s\"n\":%lu,"
              "\"ax\":%s,\"ay\":%s,\"az\":%s,\"gx\":%s,\"gy\":%s,\"gz\":%s}",
              telemetry_session_valid ? 3U : 2U, telemetry_session_valid ? "\"k\":\"b\"," : "\"type\":\"motion\"," , sessionField,
              (unsigned long)currentData.sampleNumber,
              jsonValue(imuValues[3]), jsonValue(imuValues[4]), jsonValue(imuValues[5]),
              jsonValue(imuValues[6]), jsonValue(imuValues[7]), jsonValue(imuValues[8]));
          if (motionLength > 0 && (size_t)motionLength < sizeof motion)
          {
              SendPacket("LoRa motion JSON: "); SendPacket(motion); SendPacket("\r\n");
              if (LoRa_SendText(motion, (size_t)motionLength) != HAL_OK)
                  SendPacket("LoRa: motion TX failed\r\n");
          }
          else SendPacket("LoRa: motion JSON packet too large\r\n");
      }

      // =====================================
      // SAMPLE INTERVAL
      // =====================================

      // Log after the radio transmission. Storage status describes the last write.
      BuoyLog_Append(currentData.sampleNumber, currentData.timestamp, rtcTime,
                     strcmp(waterJSON, "null") ? waterJSON : "",
                     strcmp(airJSON, "null") ? airJSON : "",
                     strcmp(humidityJSON, "null") ? humidityJSON : "", imuCsv, gpsValid ? gpsLat : "", gpsValid ? gpsLon : "");

      while (HAL_GetTick() - sampleStart < SAMPLE_INTERVAL_MS)
      {
          gps_drain();
          uint8_t input;
          if (HAL_UART_Receive(&huart2, &input, 1, 0) == HAL_OK &&
              (input == 's' || input == 'S'))
          {
              BuoyLog_Stop();
          }
          HAL_Delay(1);
      }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_256;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LORA_CS_GPIO_Port, LORA_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, LORA_RST_Pin|ONEWIRE_Pin|SD_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : LORA_CS_Pin */
  GPIO_InitStruct.Pin = LORA_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LORA_CS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LORA_DIO0_Pin */
  GPIO_InitStruct.Pin = LORA_DIO0_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(LORA_DIO0_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LORA_RST_Pin SD_CS_Pin */
  GPIO_InitStruct.Pin = LORA_RST_Pin|SD_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : ONEWIRE_Pin */
  GPIO_InitStruct.Pin = ONEWIRE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(ONEWIRE_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
