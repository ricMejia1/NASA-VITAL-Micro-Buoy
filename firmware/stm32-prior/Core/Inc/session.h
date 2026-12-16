#ifndef BUOY_SESSION_H
#define BUOY_SESSION_H
#include <stdint.h>
/* Returns one only after the new counter was appended, synced and closed. */
int Session_Advance(uint32_t *session);
#endif
