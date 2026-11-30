/*
 * iot_monitor - MQTT IoT device monitor
 * Subscribes to device telemetry, tracks devices, and publishes alerts.
 */

#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include "mqtt_client.h"
#include "app.h"
#include "config.h"
#include "display.h"

#define SUMMARY_INTERVAL 60 /* seconds between device summaries */
#define SILENT_TIMEOUT 30   /* seconds without data before a device counts as silent */

/* Cleared by the signal handler to stop the main loop */
static volatile sig_atomic_t running = 1;

/* Reports each device once when it has sent nothing for SILENT_TIMEOUT seconds. Call with the lock held. */
static void check_silent(app_t *app, time_t now)
{
    for (size_t i = 0; i < app->devices.count; i++)
    {
        device_t *dev = &app->devices.items[i];
        long elapsed = (long)(now - dev->last_seen);
        if (!dev->silent && elapsed > SILENT_TIMEOUT)
        {
            printf("WARNING %s: no data for %lds\n\n", dev->data.device_id, elapsed);
            if (app->log)
                fprintf(app->log, "WARNING %s: no data for %lds\n\n", dev->data.device_id, elapsed);
            dev->silent = true;
        }
    }
}

/* Only sets a flag: async-signal-safe */
static void handle_signal(int sig)
{
    (void)sig;
    running = 0;
}

int main(int argc, char *argv[])
{
    /* Flush stdout at every newline, even when piped or run as a service */
    setvbuf(stdout, NULL, _IOLBF, 0);

    config_t cfg;
    app_t app;

    devices_init(&app.devices);
    pthread_mutex_init(&app.lock, NULL);

    config_result_t result = config_parse(argc, argv, &cfg);
    app.thresholds = cfg.thresholds;

    if (result == CONFIG_EXIT)
        return 0;
    if (result == CONFIG_ERROR)
        return 1;

    /* Open the -o log file (append) */
    app.log = NULL;
    if (cfg.log_path)
    {
        app.log = fopen(cfg.log_path, "a");
        if (app.log == NULL)
        {
            fprintf(stderr, "Cannot open log file '%s': %s\n", cfg.log_path, strerror(errno));
            return 1;
        }
        setvbuf(app.log, NULL, _IOLBF, 0);
    }

    /* Ctrl+C (SIGINT) and systemctl stop (SIGTERM) trigger a clean shutdown */
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    struct mosquitto *mosq = mqtt_start(&cfg, &app);
    if (mosq == NULL)
    {
        return 1;
    }

    /* Network thread handles messages; this loop checks silent devices and prints summaries */
    time_t next_summary = time(NULL) + SUMMARY_INTERVAL;
    while (running)
    {
        sleep(1);
        time_t now = time(NULL);

        /* Lock: the network thread may be changing the table */
        pthread_mutex_lock(&app.lock);
        check_silent(&app, now);
        if (now >= next_summary)
        {
            display_summary(stdout, &app.devices, now);
            next_summary = now + SUMMARY_INTERVAL;
        }
        pthread_mutex_unlock(&app.lock);
    }

    printf("Shutting Down...\n");

    mqtt_stop(mosq);
    if (app.log)
    {
        fclose(app.log);
    }
    /* Network thread is stopped, so no lock needed */
    display_summary(stdout, &app.devices, time(NULL));
    devices_free(&app.devices);
    pthread_mutex_destroy(&app.lock);

    return 0;
}
