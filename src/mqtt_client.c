#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <mosquitto.h>
#include <cjson/cJSON.h>
#include "mqtt_client.h"
#include "telemetry.h"
#include "devices.h"
#include "display.h"
#include "app.h"
#include "alerts.h"

#define SUBACK_FAILURE 0x80     /* broker refused the subscription */
#define MQTT_QOS 1              /* at least once */
#define CLIENT_ID "iot_monitor" /* fixed so the broker remembers us */
#define CLEAN_SESSION false     /* keep subscription + queue while offline */

/* Reconnect backoff: 1s, 2s, 4s, 8s, then every 10s */
#define RECONNECT_DELAY_MIN 1
#define RECONNECT_DELAY_MAX 10

#define KEEPALIVE_SECONDS 60
#define TELEMETRY_TOPIC "iot/devices/+/telemetry"

/* Publishes one alert as JSON to iot/devices/<id>/alert; prints a warning on failure. */
static void publish_alert(struct mosquitto *mosq, const device_t *dev, alert_type_t type)
{
    cJSON *root = cJSON_CreateObject();
    if (root == NULL)
    {
        fprintf(stderr, "Out of memory: alert for %s not published\n", dev->data.device_id);
        return;
    }
    cJSON_AddStringToObject(root, "device_id", dev->data.device_id);
    cJSON_AddStringToObject(root, "alert", alerts_name(type));
    cJSON_AddNumberToObject(root, "value", alerts_value(type, &dev->data));
    cJSON_AddNumberToObject(root, "timestamp", (double)dev->data.timestamp);

    /* New malloc'd string; the tree is no longer needed after printing */
    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (json == NULL)
    {
        fprintf(stderr, "Out of memory: alert for %s not published\n", dev->data.device_id);
        return;
    }

    char topic[128];
    snprintf(topic, sizeof topic, "iot/devices/%s/alert", dev->data.device_id);

    /* libmosquitto copies the payload, so json can be freed */
    int rc = mosquitto_publish(mosq, NULL, topic, (int)strlen(json), json, MQTT_QOS, false);
    if (rc != MOSQ_ERR_SUCCESS)
        fprintf(stderr, "Failed to publish alert to %s: %s\n", topic, mosquitto_strerror(rc));

    cJSON_free(json);
}

/* Called by the network thread when the broker answers CONNECT */
static void on_connect(struct mosquitto *mosq, void *userdata, int rc)
{
    (void)userdata;

    if (rc != 0)
    {
        fprintf(stderr, "Connection rejected: %s\n", mosquitto_connack_string(rc));
        return;
    }
    printf("Connected to broker\n");
    int sub_rc = mosquitto_subscribe(mosq, NULL, TELEMETRY_TOPIC, MQTT_QOS);
    if (sub_rc != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to subscribe: %s\n", mosquitto_strerror(sub_rc));
    }
}

/* rc != 0 means the connection was lost; the network thread retries by itself. */
static void on_disconnect(struct mosquitto *mosq, void *userdata, int rc)
{
    (void)mosq;
    (void)userdata;
    if (rc != 0)
        fprintf(stderr, "Connection lost: %s Reconnecting...\n", mosquitto_strerror(rc));
}

/* Called by the network thread for every message: parse, store, display, alert. */
static void on_message(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *msg)
{
    app_t *app = userdata;

    telemetry_t t;
    telemetry_result_t rc = telemetry_parse(msg->payload, msg->payloadlen, &t);
    if (rc != TELEMETRY_OK)
    {
        fprintf(stderr, "Invalid telemetry on %s: %s\n", msg->topic, telemetry_strerror(rc));
    }
    else
    {
        /* Lock while using the table or e (a pointer into it) */
        pthread_mutex_lock(&app->lock);
        device_t *e = devices_update(&app->devices, &t, time(NULL));
        if (e == NULL)
        {
            fprintf(stderr, "Out of memory: %s not stored\n", t.device_id);
            pthread_mutex_unlock(&app->lock);
            return;
        }

        /* Was reported silent by the main thread: say it is back once */
        if (e->silent)
        {
            printf("%s is back online\n\n", e->data.device_id);
            if (app->log)
                fprintf(app->log, "%s is back online\n\n", e->data.device_id);
            e->silent = false;
        }

        display_reading(stdout, e);
        if (app->log)
            display_reading(app->log, e);

        unsigned now = alerts_check(&e->data, &app->thresholds);
        unsigned edge = now & ~e->active_alerts;
        e->active_alerts = now;

        for (unsigned bit = ALERT_HIGH_TEMPERATURE; bit <= ALERT_LOW_BATTERY; bit <<= 1)
        {
            if (edge & bit)
            {
                display_alert(stdout, e, bit);
                if (app->log)
                    display_alert(app->log, e, bit);
                publish_alert(mosq, e, bit);
            }
        }
        pthread_mutex_unlock(&app->lock);
    }
}

/* Called when the broker answers SUBSCRIBE; checks what it granted. */
static void on_subscribe(struct mosquitto *mosq, void *userdata, int mid,
                         int qos_count, const int *granted_qos)
{
    (void)mosq;
    (void)userdata;
    (void)mid;

    if (qos_count < 1 || granted_qos[0] == SUBACK_FAILURE)
    {
        fprintf(stderr, "Subscription to %s refused by broker\n", TELEMETRY_TOPIC);
        return;
    }
    if (granted_qos[0] < MQTT_QOS)
        fprintf(stderr, "Broker granted QoS %d instead of %d\n", granted_qos[0], MQTT_QOS);

    printf("Subscribed to %s (QoS %d)\n", TELEMETRY_TOPIC, granted_qos[0]);
}

struct mosquitto *mqtt_start(const config_t *cfg, void *userdata)
{
    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to initialize libmosquitto\n");
        return NULL;
    }

    /* Fixed id + persistent session; userdata goes to the callbacks */
    struct mosquitto *mosq = mosquitto_new(CLIENT_ID, CLEAN_SESSION, userdata);
    if (mosq == NULL)
    {
        fprintf(stderr, "Failed to create MQTT client\n");
        mosquitto_lib_cleanup();
        return NULL;
    }

    /* Register callbacks before connecting */
    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_subscribe_callback_set(mosq, on_subscribe);
    mosquitto_disconnect_callback_set(mosq, on_disconnect);
    mosquitto_message_callback_set(mosq, on_message);

    /* Exponential backoff between automatic reconnect attempts */
    mosquitto_reconnect_delay_set(mosq, RECONNECT_DELAY_MIN, RECONNECT_DELAY_MAX, true);

    printf("Connecting to %s:%d\n", cfg->host, cfg->port);
    int rc = mosquitto_connect(mosq, cfg->host, cfg->port, KEEPALIVE_SECONDS);
    if (rc != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to connect to %s:%d: %s\n", cfg->host, cfg->port, mosquitto_strerror(rc));
        mosquitto_destroy(mosq);
        mosquitto_lib_cleanup();
        return NULL;
    }

    /* Network thread: reads incoming packets, sends pings, calls the callbacks */
    rc = mosquitto_loop_start(mosq);
    if (rc != MOSQ_ERR_SUCCESS)
    {
        fprintf(stderr, "Failed to start network loop: %s\n", mosquitto_strerror(rc));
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
