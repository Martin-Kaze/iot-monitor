#ifndef DISPLAY_H
#define DISPLAY_H

#include "devices.h"
#include "alerts.h"
#include <stdio.h>

/* Prints one reading as "[HH:MM:SS] Device: ..." to out. */
void display_reading(FILE *out, const device_t *dev);

/* Prints one alert as "[HH:MM:SS] WARNING <id>: <ALERT> (<value>)" to out. */
void display_alert(FILE *out, const device_t *dev, alert_type_t type);

/* Prints a table of all devices with time since last message to out. */
void display_summary(FILE *out, const devices_t *d, time_t now);

#endif
