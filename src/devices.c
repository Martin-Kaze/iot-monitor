#include "devices.h"
#include <stdlib.h>
#include <string.h>

void devices_init(devices_t *d)
{
    d->capacity = 0;
    d->count = 0;
    d->items = NULL;
}

void devices_free(devices_t *d)
{
    d->capacity = 0;
    d->count = 0;
    free(d->items);
    d->items = NULL;
}

device_t *devices_update(devices_t *d, const telemetry_t *t, time_t now)
{
    /* Known device: update its data, keep its alert and silent state */
    for (size_t i = 0; i < d->count; i++)
    {
        if (strcmp(d->items[i].data.device_id, t->device_id) == 0)
        {
            d->items[i].last_seen = now;
            d->items[i].data.battery = t->battery;
            d->items[i].data.humidity = t->humidity;
            d->items[i].data.temperature = t->temperature;
            d->items[i].data.timestamp = t->timestamp;
            return &d->items[i];
        }
    }

    /* New device: grow the array if full (4, 8, 16, ...) */
    if (d->count == d->capacity)
    {
        size_t new_cap = (d->capacity == 0) ? 4 : d->capacity * 2;
        device_t *temp = realloc(d->items, new_cap * sizeof *temp);
        if (temp == NULL)
        {
            return NULL;
        }
        d->items = temp;
        d->capacity = new_cap;
    }

    device_t *e = &d->items[d->count++];
    e->data = *t;
    e->active_alerts = 0;
    e->last_seen = now;
    e->silent = false;

    return e;
}
