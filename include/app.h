#ifndef APP_H
#define APP_H

#include <stdio.h>
#include <pthread.h>
#include "devices.h"
#include "alerts.h"

/* Everything the MQTT callbacks need, passed as userdata. */
typedef struct app {
    devices_t devices;        /* the device table */
    thresholds_t thresholds;  /* alert limits */
    FILE *log;                /* -o log file, or NULL */
    pthread_mutex_t lock;     /* guards devices (main + network thread) */
} app_t;

#endif
