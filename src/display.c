#include "display.h"
#include <stdio.h>
#include <time.h>

/* Prints one reading in the task's format, followed by a blank line. */
void display_reading(FILE *out, const device_t *dev)
{
    const telemetry_t *d = &dev->data;

    /* fallback if conversion fails */
    char buf[16];
    struct tm tm;
    time_t ts = (time_t)d->timestamp;
    if (localtime_r(&ts, &tm) == NULL || strftime(buf, sizeof buf, "%H:%M:%S", &tm) == 0)
        snprintf(buf, sizeof buf, "??:??:??");

    fprintf(out, "[%s] Device: %s\n", buf, d->device_id);
    fprintf(out, "Temperature: %.1f C\n", d->temperature);
    fprintf(out, "Humidity:    %.1f %%\n", d->humidity);
    fprintf(out, "Battery:     %d %%\n", d->battery);
    fprintf(out, "\n");
}