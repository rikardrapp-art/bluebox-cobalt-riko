#ifndef BLUEBOX_MARKERS_PARAMS_H
#define BLUEBOX_MARKERS_PARAMS_H
/* Markers (MARKERS.md): 8 per project, each a beat (960 ticks), saved in
 * the transport set like the punch points. Two markers per setting: bits
 * 0..14 and 15..29 hold beat+1 (0 = empty), so 8191 bars are reachable.
 * The ids are free in stock and Cobalt and fall on the transport node's
 * default case on the M7 (0x08057870): a value sent there is ignored. */
#include <stdint.h>
#define MARKERS_MAX   8u
#define MARKERS_BEAT  960
#define MARKERS_FIELD 0x7fffu
static const uint16_t markers_ids[MARKERS_MAX/2u]={0x17eu,0x17fu,0x181u,0x189u};
static const char *const markers_keys[MARKERS_MAX/2u]={"transmark12","transmark34","transmark56","transmark78"};
#endif
