#ifndef GPS_RING_H
#define GPS_RING_H
#include <stdint.h>
#define GPS_RING_SIZE 4096U
typedef struct { uint8_t data[GPS_RING_SIZE]; volatile uint16_t in, out; volatile uint32_t dropped; } GPS_Ring;
/* Single interrupt producer, single foreground consumer on Cortex-M4. */
static inline void GPS_RingPush(GPS_Ring *r,uint8_t c) {
    uint16_t next=(uint16_t)((r->in+1U)%GPS_RING_SIZE);
    if(next==r->out) { ++r->dropped; return; }
    r->data[r->in]=c; r->in=next;
}
static inline int GPS_RingPop(GPS_Ring *r,uint8_t *c) {
    if(r->out==r->in)return 0;
    *c=r->data[r->out];r->out=(uint16_t)((r->out+1U)%GPS_RING_SIZE);return 1;
}
#endif
