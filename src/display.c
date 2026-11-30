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

/* Prints all devices as a table with seconds since each one's last message. */
void display_summary(FILE *out, const devices_t *d, time_t now)
{
    fprintf(out, "--- Devices (%zu) ---\n", d->count);
    if (d->count == 0)
    {
        fprintf(out, "(no devices yet)\n\n");
        return;
    }

    fprintf(out, "%-12s %8s %8s %5s  %s\n", "DEVICE", "TEMP", "HUM", "BAT", "LAST SEEN");
    for (size_t i = 0; i < d->count; i++)
    {
        const device_t *dev = &d->items[i];
        fprintf(out, "%-12s %6.1f C %6.1f %% %3d %%  %lds ago%s\n",
                dev->data.device_id, dev->data.temperature, dev->data.humidity,
                dev->data.battery, (long)(now - dev->last_seen),
                dev->silent ? " (SILENT)" : "");
    }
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
