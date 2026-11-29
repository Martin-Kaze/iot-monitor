#ifndef ALERTS_H
#define ALERTS_H

#include "telemetry.h"

/* Default thresholds from the task; config can override them. */
#define ALERTS_DEFAULT_TEMP_MAX 30.0
#define ALERTS_DEFAULT_HUMIDITY_MAX 80.0
#define ALERTS_DEFAULT_BATTERY_MIN 20

/* Alert flags; each owns one bit so several fit in one mask. */
typedef enum
{
    ALERT_HIGH_TEMPERATURE = 1 << 0, /* temperature > temp_max */
    ALERT_HIGH_HUMIDITY = 1 << 1,    /* humidity > humidity_max */
    ALERT_LOW_BATTERY = 1 << 2,      /* battery < battery_min */
} alert_type_t;

/* Limits that trigger alerts. */
typedef struct thresholds
{
    double temp_max;     /* Degrees Celsius, alert above */
    double humidity_max; /* %, alert above */
    int battery_min;     /* %, alert below */
} thresholds_t;

/* Returns a mask of all alerts this reading triggers. */
unsigned alerts_check(const telemetry_t *t, const thresholds_t *th);

/* Returns the alert's name, e.g. "LOW_BATTERY". */
const char *alerts_name(alert_type_t a);

/* Returns the reading's value that the alert is about. */
double alerts_value(alert_type_t a, const telemetry_t *t);

#endif
