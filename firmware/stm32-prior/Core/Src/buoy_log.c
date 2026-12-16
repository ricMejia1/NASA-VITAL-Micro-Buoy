#include "buoy_log.h"
#include "main.h"
#include "FatFs/ff.h"
#include "FatFs/diskio.h"
#include <stdio.h>
#include <string.h>
extern void SD_Diagnostics(char *buffer, size_t size);

// New file avoids mixing the older ten-column BUOY.CSV with the combined schema.
static const char buoyHeader[] =
    "sample,elapsed_ms,rtc_time,water_temp_c,air_temp_c,humidity_pct,"
    "battery_v,solar_w,latitude,longitude,roll_deg,pitch_deg,heading_deg,"
    "accel_x_mps2,accel_y_mps2,accel_z_mps2,gyro_x_dps,gyro_y_dps,gyro_z_dps\r\n";

typedef struct {
    const char *name;
    const char *header;
    FIL file;
    unsigned open;
    unsigned ready;
} CsvLog;

static CsvLog buoyLog = {.name = "BUOY2.CSV", .header = buoyHeader};
static FATFS volume;
static void (*sendReport)(const char *);
static unsigned mounted;
static unsigned lastSampleSaved;
static unsigned announcedFirstSample;

static void reportFailure(const char *name, const char *stage, FRESULT result)
{
    char message[100];
    snprintf(message, sizeof(message), "SD: %s %s failed (FatFs %u)\r\n",
             name, stage, (unsigned)result);
    sendReport(message);
}

static FRESULT writeExact(FIL *file, const char *data, UINT size)
{
    UINT written = 0;
    FRESULT result = f_write(file, data, size, &written);
    if (result == FR_OK && written != size)
        return FR_DENIED;
    return result;
}

static FRESULT prepareFile(CsvLog *log)
{
    FIL *file = &log->file;
    size_t headerLength = strlen(log->header);
    FRESULT result = f_open(file, log->name, FA_READ | FA_WRITE | FA_OPEN_ALWAYS);
    if (result != FR_OK)
        return result;
    log->open = 1;

    if (f_size(file) == 0)
        return writeExact(file, log->header, (UINT)headerLength);

    // Preserve existing data and reject a different schema or incomplete last line.
    char existing[sizeof(buoyHeader) - 1U];
    UINT read = 0;
    result = f_read(file, existing, (UINT)headerLength, &read);
    if (result != FR_OK)
        return result;
    if (read != headerLength || memcmp(existing, log->header, headerLength) != 0)
        return FR_INVALID_OBJECT;

    result = f_lseek(file, f_size(file) - 1U);
    if (result != FR_OK)
        return result;
    char last;
    result = f_read(file, &last, 1, &read);
    if (result != FR_OK)
        return result;
    return read == 1 && last == '\n' ? FR_OK : FR_INVALID_OBJECT;
}

static void startFile(CsvLog *log)
{
    FRESULT result = prepareFile(log);
    if (result != FR_OK)
    {
        reportFailure(log->name, "open/header check or write", result);
        return;
    }
    result = f_sync(&log->file);
    if (result != FR_OK)
    {
        reportFailure(log->name, "initial sync", result);
        return;
    }
    log->ready = 1;
    char message[80];
    snprintf(message, sizeof(message), "SD: %s ready; send s over USART2 to stop logging\r\n",
             log->name);
    sendReport(message);
}

void BuoyLog_Start(void (*report)(const char *))
{
    sendReport = report;
    unsigned attempt;
    for (attempt = 0; attempt < 3; ++attempt) {
        if (!(disk_initialize(0) & STA_NOINIT)) break;
        char diagnostic[160];
        SD_Diagnostics(diagnostic, sizeof diagnostic);
        sendReport(diagnostic);
        sendReport("SD: initialization failed; retrying after 1 second\r\n");
        HAL_Delay(1000);
    }
    if (attempt == 3) { reportFailure("card", "initialization", FR_NOT_READY); return; }
    sendReport("SD: card initialized\r\n");

    FRESULT result = f_mount(&volume, "0:", 1);
    if (result != FR_OK || volume.fs_type != FS_FAT32)
    {
        reportFailure("FAT32", "mount", result == FR_OK ? FR_NO_FILESYSTEM : result);
        (void)f_mount(NULL, "0:", 0);
        return;
    }

    mounted = 1;
    startFile(&buoyLog);
}

static unsigned appendRow(CsvLog *log, const char *row, int size, size_t capacity)
{
    if (!log->ready)
        return 0;
    const char *stage = "row formatting";
    FRESULT result = FR_INVALID_PARAMETER;
    if (size >= 0 && (size_t)size < capacity)
    {
        stage = "sample write";
        result = writeExact(&log->file, row, (UINT)size);
        if (result == FR_OK)
        {
            stage = "sample sync";
            result = f_sync(&log->file);
        }
    }
    if (result != FR_OK)
    {
        reportFailure(log->name, stage, result);
        log->ready = 0;
        return 0;
    }
    return 1;
}

void BuoyLog_Append(uint32_t sample, uint32_t elapsedMs, const char *rtcTime,
                    const char *water, const char *air, const char *humidity,
                    const char *const imu[9], const char *latitude, const char *longitude)
{
    if (!buoyLog.ready)
        return;

    char row[256];
    int size = snprintf(row, sizeof(row),
                        "%lu,%lu,%s,%s,%s,%s,,,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s\r\n",
                        (unsigned long)sample, (unsigned long)elapsedMs,
                        rtcTime, water, air, humidity, latitude, longitude,
                        imu[0], imu[1], imu[2], imu[3], imu[4], imu[5], imu[6], imu[7], imu[8]);
    lastSampleSaved = appendRow(&buoyLog, row, size, sizeof(row));
    if (lastSampleSaved && !announcedFirstSample)
    {
        sendReport("SD: first combined sample synced to BUOY2.CSV\r\n");
        announcedFirstSample = 1;
    }
}

static unsigned closeFile(CsvLog *log)
{
    log->ready = 0;
    if (!log->open)
        return 1;
    FRESULT result = f_close(&log->file); // FatFs syncs before closing.
    if (result != FR_OK)
    {
        reportFailure(log->name, "close/sync", result);
        return 0;
    }
    log->open = 0;
    return 1;
}

void BuoyLog_Stop(void)
{
    if (!mounted)
    {
        sendReport("SD: logging is inactive\r\n");
        return;
    }

    unsigned buoyClosed = closeFile(&buoyLog);
    lastSampleSaved = 0;
    if (!buoyClosed)
    {
        sendReport("SD: logging stopped; clean close not confirmed\r\n");
        return;
    }
    FRESULT result = f_mount(NULL, "0:", 0);
    if (result != FR_OK)
    {
        reportFailure("volume", "unmount", result);
        sendReport("SD: logging stopped; unmount not confirmed\r\n");
        return;
    }
    mounted = 0;
    sendReport("SD: logging stopped; BUOY2.CSV closed and card unmounted\r\n");
}

unsigned BuoyLog_IsReady(void)
{
    return buoyLog.ready;
}

unsigned BuoyLog_LastSampleSaved(void)
{
    return lastSampleSaved;
}
