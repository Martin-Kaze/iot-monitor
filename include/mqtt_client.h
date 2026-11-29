#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include "config.h"

/* Opaque libmosquitto client (defined inside the library). */
struct mosquitto;

/* Connects and starts the network thread; userdata goes to the callbacks. NULL on failure. */
struct mosquitto *mqtt_start(const config_t *cfg, void *userdata);

/* Disconnects and frees everything from mqtt_start. */
void mqtt_stop(struct mosquitto *mosq);

#endif
