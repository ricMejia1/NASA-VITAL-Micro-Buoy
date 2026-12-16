#ifndef BUOY_LOG_H
#define BUOY_LOG_H

#include <stdint.h>

void BuoyLog_Start(void (*report)(const char *));
void BuoyLog_Append(uint32_t sample, uint32_t elapsedMs, const char *rtcTime,
                    const char *water, const char *air, const char *humidity,
                    const char *const imu[9], const char *latitude, const char *longitude);
void BuoyLog_Stop(void);
unsigned BuoyLog_IsReady(void);
unsigned BuoyLog_LastSampleSaved(void);

#endif
