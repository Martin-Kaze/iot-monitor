#include <stdio.h>
#include <stdbool.h>
#include <mosquitto.h>
#include "mqtt_client.h"
#include "telemetry.h"
#include "devices.h"
#include <time.h>

#define KEEPALIVE_SECONDS 60
#define TELEMETRY_TOPIC "iot/devices/+/telemetry"

/* Called by the network thread when the broker answers CONNECT */
static void on_connect(struct mosquitto *mosq, void *userdata, int rc)
{

    (void)userdata;

    if (rc != 0)
    {
        fprintf(stderr, "Connection rejected : %s\n", mosquitto_connack_string(rc));
        return;
    }
    int sub_rc = mosquitto_subscribe(mosq, NULL, TELEMETRY_TOPIC, 0);
    if (sub_rc != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed subscription : %s\n", mosquitto_strerror(sub_rc));
    }
    else
    {
        printf("Subscribed to %s\n", TELEMETRY_TOPIC);
    }
}

/* Called by the network thread for every received message.*/
static void on_message(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *msg)
{
    (void)mosq;

    devices_t *devices = userdata;

    telemetry_t t;
    telemetry_result_t rc = telemetry_parse(msg->payload, msg->payloadlen, &t);
    if (rc != TELEMETRY_OK)
    {
        fprintf(stderr, "Invalid telemetry on %s: %s\n", msg->topic, telemetry_strerror(rc));
    }
    else
    {
        device_t *e = devices_update(devices, &t, time(NULL));
        if (e == NULL)
        {
            fprintf(stderr, "Out of memory: %s not stored\n", t.device_id);
            return;
        }
        printf("Device: %s\n"
               "Temperature: %.1f C\n"
               "Humidity: %.1f %%\n"
               "Battery: %d %%\n",
               e->data.device_id, e->data.temperature, e->data.humidity, e->data.battery);
    }
}

struct mosquitto *mqtt_start(const config_t *cfg, void *userdata)
{

    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to initialize libmosquitto\n");
        return NULL;
    }
    /* NULL id = random client id; requires clean_session = true , passing userdata to the callback*/
    struct mosquitto *mosq = mosquitto_new(NULL, true, userdata);
    if (mosq == NULL)
    {
        fprintf(stderr, "Failed to create MQTT client\n");
        mosquitto_lib_cleanup();
        return NULL;
    }

    /* Register callbacks before connecting */
    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_message_callback_set(mosq, on_message);

    int rc = mosquitto_connect(mosq, cfg->host, cfg->port, KEEPALIVE_SECONDS);
    if (rc != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to connect to %s:%d: %s\n", cfg->host, cfg->port, mosquitto_strerror(rc));
        mosquitto_destroy(mosq);
        mosquitto_lib_cleanup();
        return NULL;
    }
    printf("Connected to %s:%d\n", cfg->host, cfg->port);

    /* Network thread: reads incoming packets, sends pings, calls the callbacks */
    rc = mosquitto_loop_start(mosq);

    if (rc != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to start loop, error: %s \n", mosquitto_strerror(rc));
        mosquitto_disconnect(mosq);
        mosquitto_destroy(mosq);
        mosquitto_lib_cleanup();
        return NULL;
    }

    return mosq;
}

void mqtt_stop(struct mosquitto *mosq)
{
    mosquitto_disconnect(mosq);
    mosquitto_loop_stop(mosq, false);
    mosquitto_destroy(mosq);
    mosquitto_lib_cleanup();
}