/*
 * iot_monitor - MQTT IoT device monitor
 * Subscribes to device telemetry, tracks devices, and publishes alerts.
 */

#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include "mqtt_client.h"
#include "app.h"
#include "config.h"

/* Cleared by the signal handler to stop the main loop */
static volatile sig_atomic_t running = 1;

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

    config_result_t result = config_parse(argc, argv, &cfg);
    app.thresholds = cfg.thresholds;

    if (result == CONFIG_EXIT)
        return 0;
    if (result == CONFIG_ERROR)
        return 1;

    app.log = NULL;
    if (cfg.log_path) {
        app.log = fopen(cfg.log_path, "a");
        if (app.log == NULL) {
            fprintf(stderr, "Cannot open log file '%s': %s\n", cfg.log_path, strerror(errno));
            return 1;
        }
        setvbuf(app.log, NULL, _IOLBF, 0);
    }
    else{
        fprintf(stderr, "Error: %s\n",strerror(errno));
        return 1;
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

    /* Network thread does the work; wait until a signal clears running */
    while (running)
    {
        sleep(1);
    }

    printf("Shutting Down...\n");

    mqtt_stop(mosq);
    if(app.log){
        fclose(app.log);
    }
    devices_free(&app.devices);

    return 0;
}