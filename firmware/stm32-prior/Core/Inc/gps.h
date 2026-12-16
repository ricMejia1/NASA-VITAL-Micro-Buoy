#ifndef BUOY_GPS_H
#define BUOY_GPS_H
#include <stdint.h>
#include <stddef.h>
#define GPS_FIX_TIMEOUT_MS 15000U
#define GPS_SENTENCE_CAP 128U
typedef struct {
    uint32_t valid_nmea, checksum_errors, malformed, sentence_overflows, sentences;
    char line[GPS_SENTENCE_CAP]; unsigned len, collecting;
    double lat, lon; uint32_t fix_tick, epoch, utc_epoch, utc_tick, gga_tick, gga_epoch;
    unsigned fix, ever_fix, utc_valid, sats_valid, sats, epoch_seen;
    uint32_t last_epoch, epoch_tick;
    char utc[21];
} GPS_State;
void GPS_Init(GPS_State *s);
void GPS_Invalidate(GPS_State *s);
void GPS_Feed(GPS_State *s, char c, uint32_t now);
int GPS_HasFix(const GPS_State *s, uint32_t now);
int GPS_HasUTC(const GPS_State *s, uint32_t now);
int GPS_HasSatellites(const GPS_State *s, uint32_t now);
#endif
