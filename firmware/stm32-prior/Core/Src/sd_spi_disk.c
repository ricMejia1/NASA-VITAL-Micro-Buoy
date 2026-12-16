#include "main.h"
#include "FatFs/ff.h"
#include "FatFs/diskio.h"
#include <string.h>
#include <stdio.h>

extern SPI_HandleTypeDef hspi1;

enum {
    SD_SECTOR_SIZE = 512,
    SD_TOKEN = 0xFE,
    SD_SPI_TIMEOUT = 30,
    SD_READY_TIMEOUT = 500
};

static DSTATUS status = STA_NOINIT;
static uint8_t blockAddressing;
static uint8_t transferFailed;
static uint8_t diag_cmd0, diag_cmd8, diag_cmd55, diag_acmd41, diag_cmd58;
static uint32_t diag_spi_errors, diag_timeouts, diag_hal_error;

void SD_Diagnostics(char *buffer, size_t size)
{
    snprintf(buffer, size, "SD: CMD0=%02X CMD8=%02X CMD55=%02X ACMD41=%02X CMD58=%02X SPIerr=%lu HAL=0x%lX timeouts=%lu CS=%u\r\n",
        diag_cmd0, diag_cmd8, diag_cmd55, diag_acmd41, diag_cmd58,
        (unsigned long)diag_spi_errors, (unsigned long)diag_hal_error,
        (unsigned long)diag_timeouts,
        (unsigned)HAL_GPIO_ReadPin(SD_CS_GPIO_Port, SD_CS_Pin));
}
static uint8_t sectorTransmit[SD_SECTOR_SIZE];
static uint8_t sectorReceive[SD_SECTOR_SIZE];

static uint8_t exchange(uint8_t tx)
{
    uint8_t rx = 0xFF;
    if (!transferFailed &&
        HAL_SPI_TransmitReceive(&hspi1, &tx, &rx, 1, SD_SPI_TIMEOUT) != HAL_OK)
    {
        transferFailed = 1;
        ++diag_spi_errors;
        diag_hal_error = HAL_SPI_GetError(&hspi1);
    }
    return rx;
}

static void deselect(void)
{
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
    // Clock the card once more so it releases MISO before LoRa uses SPI1.
    transferFailed = 0;
    (void)exchange(0xFF);
}

static uint8_t waitReady(uint32_t timeout)
{
    uint32_t start = HAL_GetTick();
    do
    {
        uint8_t response = exchange(0xFF);
        if (transferFailed)
            return 0;
        if (response == 0xFF)
            return 1;
    } while (HAL_GetTick() - start < timeout);
    ++diag_timeouts;
    return 0;
}

static uint8_t selectCard(void)
{
    // Both drivers run synchronously in main, with no SPI use from interrupts.
    HAL_GPIO_WritePin(LORA_CS_GPIO_Port, LORA_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
    transferFailed = 0;
    return waitReady(SD_READY_TIMEOUT);
}

// CS remains low across the command response and its data phase.
static uint8_t command(uint8_t index, uint32_t arg, uint8_t crc)
{
    if (!waitReady(SD_READY_TIMEOUT))
        return 0xFF;

    (void)exchange(0x40U | index);
    (void)exchange((uint8_t)(arg >> 24));
    (void)exchange((uint8_t)(arg >> 16));
    (void)exchange((uint8_t)(arg >> 8));
    (void)exchange((uint8_t)arg);
    (void)exchange(crc);

    for (unsigned i = 0; i < 10 && !transferFailed; ++i)
    {
        uint8_t r1 = exchange(0xFF);
        if ((r1 & 0x80U) == 0 && !transferFailed)
            return r1;
    }
    ++diag_timeouts;
    return 0xFF;
}

static uint8_t initializeCard(void)
{
    diag_cmd0 = command(0, 0, 0x95);
    if (diag_cmd0 != 1)
        return 0;

    uint8_t r1 = command(8, 0x1AA, 0x87);
    diag_cmd8 = r1;
    uint8_t version2 = (r1 == 1);
    if (version2)
    {
        (void)exchange(0xFF);
        (void)exchange(0xFF);
        uint8_t voltage = exchange(0xFF);
        uint8_t pattern = exchange(0xFF);
        if ((voltage & 0x0F) != 1 || pattern != 0xAA)
            return 0;
    }
    else if (r1 != 0x05)
    {
        return 0;
    }

    uint32_t start = HAL_GetTick();
    do
    {
        diag_cmd55 = command(55, 0, 0x01);
        if (diag_cmd55 > 1)
            return 0;
        r1 = command(41, version2 ? 0x40000000UL : 0, 0x01);
        diag_acmd41 = r1;
        if (r1 > 1)
            return 0;
        if (r1 == 1)
            HAL_Delay(1);
    } while (r1 == 1 && HAL_GetTick() - start < 1000U);

    if (r1 != 0) {
        ++diag_timeouts;
        return 0;
    }
    diag_cmd58 = command(58, 0, 0x01);
    if (diag_cmd58 != 0)
        return 0;

    uint8_t ocr[4];
    for (unsigned i = 0; i < sizeof(ocr); ++i)
        ocr[i] = exchange(0xFF);

    // Require power-up complete and support for the card's 3.3 V supply.
    if (transferFailed || !(ocr[0] & 0x80U) || !(ocr[1] & 0x30U))
        return 0;
    blockAddressing = version2 && (ocr[0] & 0x40U);
    return blockAddressing || command(16, SD_SECTOR_SIZE, 0x01) == 0;
}

DSTATUS disk_initialize(BYTE drive)
{
    if (drive != 0)
        return STA_NOINIT;
    if (!(status & STA_NOINIT))
        return status;

    diag_cmd0 = diag_cmd8 = diag_cmd55 = diag_acmd41 = diag_cmd58 = 0xFF;
    diag_spi_errors = diag_timeouts = diag_hal_error = 0;

    HAL_GPIO_WritePin(LORA_CS_GPIO_Port, LORA_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
    HAL_Delay(20);
    transferFailed = 0;
    for (unsigned i = 0; i < 10; ++i)
        (void)exchange(0xFF);

    uint8_t ready = !transferFailed && selectCard() && initializeCard();
    deselect();
    if (ready && !transferFailed)
        status = 0;
    return status;
}

DSTATUS disk_status(BYTE drive)
{
    // There is no card-detect input. I/O errors invalidate the status.
    return drive == 0 ? status : STA_NOINIT;
}

static DRESULT finishTransfer(uint8_t ok)
{
    deselect();
    if (ok && !transferFailed)
        return RES_OK;
    status = STA_NOINIT;
    return RES_ERROR;
}

static uint8_t readData(uint8_t *buffer, uint16_t size)
{
    uint32_t start = HAL_GetTick();
    uint8_t token;
    do
    {
        token = exchange(0xFF);
    } while (token == 0xFF && !transferFailed &&
             HAL_GetTick() - start < 200U);

    if (token != SD_TOKEN)
        return 0;

    memset(sectorTransmit, 0xFF, size);
    if (HAL_SPI_TransmitReceive(&hspi1, sectorTransmit, buffer, size,
                                SD_SPI_TIMEOUT) != HAL_OK)
        return 0;

    // The card sends two CRC bytes even when SPI CRC checking is disabled.
    (void)exchange(0xFF);
    (void)exchange(0xFF);
    return !transferFailed;
}

static uint8_t writeData(const uint8_t *buffer)
{
    (void)exchange(SD_TOKEN);
    if (transferFailed)
        return 0;

    memcpy(sectorTransmit, buffer, SD_SECTOR_SIZE);
    if (HAL_SPI_TransmitReceive(&hspi1, sectorTransmit, sectorReceive,
                                SD_SECTOR_SIZE, SD_SPI_TIMEOUT) != HAL_OK)
        return 0;

    (void)exchange(0xFF);
    (void)exchange(0xFF);
    uint8_t response = exchange(0xFF);
    uint8_t ready = waitReady(SD_READY_TIMEOUT);
    if ((response & 0x1FU) != 0x05 || !ready)
        return 0;

    // Verify the card reports no programming error once it is ready.
    uint8_t r1 = command(13, 0, 0x01);
    uint8_t r2 = exchange(0xFF);
    return r1 == 0 && r2 == 0 && !transferFailed;
}

static uint8_t validRange(DWORD sector, UINT count)
{
    DWORD limit = blockAddressing ? 0xFFFFFFFFUL : 0xFFFFFFFFUL / SD_SECTOR_SIZE;
    return count != 0 && sector <= limit && count - 1U <= limit - sector;
}

static uint32_t cardAddress(DWORD sector)
{
    return blockAddressing ? sector : sector * SD_SECTOR_SIZE;
}

DRESULT disk_read(BYTE drive, BYTE *buffer, DWORD sector, UINT count)
{
    if (drive != 0 || buffer == NULL || count == 0)
        return RES_PARERR;
    if (status & STA_NOINIT)
        return RES_NOTRDY;
    if (!validRange(sector, count))
        return RES_PARERR;

    for (UINT i = 0; i < count; ++i)
    {
        uint8_t ok = selectCard() && command(17, cardAddress(sector + i), 0x01) == 0
                     && readData(buffer, SD_SECTOR_SIZE);
        if (finishTransfer(ok) != RES_OK)
            return RES_ERROR;
        buffer += SD_SECTOR_SIZE;
    }
    return RES_OK;
}

DRESULT disk_write(BYTE drive, const BYTE *buffer, DWORD sector, UINT count)
{
    if (drive != 0 || buffer == NULL || count == 0)
        return RES_PARERR;
    if (status & STA_NOINIT)
        return RES_NOTRDY;
    if (!validRange(sector, count))
        return RES_PARERR;

    for (UINT i = 0; i < count; ++i)
    {
        uint8_t ok = selectCard() && command(24, cardAddress(sector + i), 0x01) == 0
                     && writeData(buffer);
        if (finishTransfer(ok) != RES_OK)
            return RES_ERROR;
        buffer += SD_SECTOR_SIZE;
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE drive, BYTE request, void *buffer)
{
    if (drive != 0 || (request != CTRL_SYNC && buffer == NULL))
        return RES_PARERR;
    if (status & STA_NOINIT)
        return RES_NOTRDY;

    switch (request)
    {
    case CTRL_SYNC:
        return finishTransfer(selectCard());

    case GET_SECTOR_SIZE:
        *(WORD *)buffer = SD_SECTOR_SIZE;
        return RES_OK;

    case GET_SECTOR_COUNT:
    {
        uint8_t csd[16];
        uint8_t ok = selectCard() && command(9, 0, 0x01) == 0
                     && readData(csd, sizeof(csd));
        DRESULT result = finishTransfer(ok);
        if (result != RES_OK)
            return result;

        if ((csd[0] >> 6) == 1)
        {
            DWORD size = ((DWORD)(csd[7] & 0x3FU) << 16) |
                         ((DWORD)csd[8] << 8) | csd[9];
            if (size == 0x3FFFFFUL)
                return RES_ERROR; // 2^32 sectors cannot fit in a DWORD.
            *(DWORD *)buffer = (size + 1U) << 10;
        }
        else if ((csd[0] >> 6) == 0)
        {
            DWORD size = ((DWORD)(csd[6] & 3U) << 10) |
                         ((DWORD)csd[7] << 2) | (csd[8] >> 6);
            unsigned shift = (csd[5] & 15U) +
                             (((csd[9] & 3U) << 1) | (csd[10] >> 7)) + 2U;
            *(DWORD *)buffer = ((size + 1U) << shift) / SD_SECTOR_SIZE;
        }
        else
        {
            return RES_ERROR;
        }
        return RES_OK;
    }

    // Formatting and TRIM are disabled in ffconf.h.
    default:
        return RES_PARERR;
    }
}
