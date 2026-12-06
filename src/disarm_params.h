#ifndef BLUEBOX_DISARM_PARAMS_H
#define BLUEBOX_DISARM_PARAMS_H
/* Auto Disarm (DISARM.md): a User Settings row (settings.tml, key
 * autodisarm). On: when a recording stops, every armed track is disarmed.
 * Id free in stock and Cobalt (tools/duck_free_ids.py). */
#define DISARM_ID 0x157u   /* 0 Off, 1 On; outside the transport ids, never sent to a node it means anything to */
#endif
