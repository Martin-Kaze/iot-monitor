#ifndef APP_H
#define APP_H

#include "devices.h"
#include "alerts.h"

/* Everything the MQTT callbacks need, passed as userdata. */
typedef struct app {
    devices_t devices;        /* the device table */
    thresholds_t thresholds;  /* alert limits */
} app_t;

#endif