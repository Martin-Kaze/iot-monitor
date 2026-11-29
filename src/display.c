#include "display.h"
#include <stdio.h>
#include <time.h>

/* Formats a Unix time as local "HH:MM:SS"; "??:??:??" if conversion fails. */
static void format_time(long long timestamp, char *buf, size_t size)
{
    struct tm tm;
    time_t ts = (time_t)timestamp;
    if (localtime_r(&ts, &tm) == NULL || strftime(buf, size, "%H:%M:%S", &tm) == 0)
        snprintf(buf, size, "??:??:??");
}

/* Prints one reading in the task's format, followed by a blank line. */
void display_reading(FILE *out, const device_t *dev)
{
    const telemetry_t *d = &dev->data;
    char buf[16];
    format_time(d->timestamp, buf, sizeof buf);

    fprintf(out, "[%s] Device: %s\n", buf, d->device_id);
    fprintf(out, "Temperature: %.1f C\n", d->temperature);
    fprintf(out, "Humidity:    %.1f %%\n", d->humidity);
    fprintf(out, "Battery:     %d %%\n", d->battery);
    fprintf(out, "\n");
}

/* Prints one alert line, followed by a blank line. */
void display_alert(FILE *out, const device_t *dev, alert_type_t type)
{
    const telemetry_t *d = &dev->data;
    char buf[16];
    format_time(d->timestamp, buf, sizeof buf);

    fprintf(out, "[%s] WARNING %s: %s (%g)\n\n", buf, d->device_id,
            alerts_name(type), alerts_value(type, d));
}
