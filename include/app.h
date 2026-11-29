#ifndef APP_H
#define APP_H

#include "devices.h"
#include "alerts.h"
#include <stdio.h>


/* Everything the MQTT callbacks need, passed as userdata. */
typedef struct app {
    devices_t devices;        /* the device table */
    thresholds_t thresholds;  /* alert limits */
    FILE *log;                /* -o log file, or NULL */
} app_t;            

#endif