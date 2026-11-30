#ifndef DEVICES_H
#define DEVICES_H

#include "telemetry.h"
#include <time.h>
#include <stddef.h>
#include <stdbool.h>

/* Latest state of one device. */
typedef struct device {
    telemetry_t data;       /* latest valid reading (has device_id inside) */
    time_t last_seen;       /* when WE received it (local clock) */
    unsigned active_alerts; /* mask of alerts that are currently on */
    bool silent;            /* already reported as silent */
} device_t;

/* Growable array of devices. */
typedef struct devices {
    device_t *items;    /* heap array */
    size_t count;       /* how many are used */
    size_t capacity;    /* how many fit before we must grow */
} devices_t;

/* Empty table, no memory allocated. */
void devices_init(devices_t *d);

/* Updates or adds t's device; returns entry, NULL if out of memory. */
device_t *devices_update(devices_t *d, const telemetry_t *t, time_t now);

/* Frees the table memory. */
void devices_free(devices_t *d);

#endif
