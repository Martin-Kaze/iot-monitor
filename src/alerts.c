#include "alerts.h"

/* Returns a mask of all alerts this reading triggers. */
unsigned alerts_check(const telemetry_t *t, const thresholds_t *th)
{
    unsigned battery_mask = 0, humidity_mask = 0, temperature_mask = 0;

    if (t->battery < th->battery_min)
    {
        battery_mask = ALERT_LOW_BATTERY;
    }
    if (t->humidity > th->humidity_max)
    {
        humidity_mask = ALERT_HIGH_HUMIDITY;
    }
    if (t->temperature > th->temp_max)
    {
        temperature_mask = ALERT_HIGH_TEMPERATURE;
    }

    return battery_mask | humidity_mask | temperature_mask;
}

/* Returns the alert's name as used in the alert JSON. */
const char *alerts_name(alert_type_t a)
{
    switch (a)
    {
    case ALERT_HIGH_TEMPERATURE:
        return "HIGH_TEMPERATURE";
    case ALERT_HIGH_HUMIDITY:
        return "HIGH_HUMIDITY";
    case ALERT_LOW_BATTERY:
        return "LOW_BATTERY";
    }
    return "UNKNOWN";
}

/* Returns the reading's value that the alert is about. */
double alerts_value(alert_type_t a, const telemetry_t *t)
{
    switch (a)
    {
    case ALERT_HIGH_TEMPERATURE:
        return t->temperature;
    case ALERT_HIGH_HUMIDITY:
        return t->humidity;
    case ALERT_LOW_BATTERY:
        return t->battery;
    }
    return 0.0;
}
