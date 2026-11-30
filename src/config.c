#include "config.h"
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <math.h>

/* Parses text as a whole number in [min, max], returns 0 or -1. */
static int parse_int(const char *text, int min, int max, int *out)
{
    char *end;
    long value = strtol(text, &end, 10);
    /* no number, junk after it, or out of range */
    if (end == text || *end != '\0' || value < min || value > max)
    {
        return -1;
    }
    *out = (int)value;
    return 0;
}

/* Parses text as a finite number in [min, max], returns 0 or -1. */
static int parse_double(const char *text, double min, double max, double *out)
{
    char *end;
    double value = strtod(text, &end);
    /* isfinite rejects nan/inf, which pass range checks */
    if (end == text || *end != '\0' || !isfinite(value) || value < min || value > max)
    {
        return -1;
    }
    *out = value;
    return 0;
}

/* Prints command-line help to out */
static void print_usage(FILE *out, const char *prog)
{
    fprintf(out, "Usage: %s [-H HOST] [-P PORT] [-o FILE] [-T TEMP] [-U HUM] [-B BAT] [-h]\n", prog);
    fprintf(out, "\n");
    fprintf(out, "Monitor IoT device telemetry over MQTT and publish alerts.\n");
    fprintf(out, "\n");
    fprintf(out, "Options:\n");
    fprintf(out, "  -H HOST   MQTT broker hostname or IP address (default: localhost)\n");
    fprintf(out, "  -P PORT   MQTT broker port, 1-65535 (default: 1883)\n");
    fprintf(out, "  -o FILE   Also write received messages and alerts to FILE\n");
    fprintf(out, "  -T TEMP   High temperature limit, -50..150 (default: %g)\n", ALERTS_DEFAULT_TEMP_MAX);
    fprintf(out, "  -U HUM    High humidity limit, 0..100 (default: %g)\n", ALERTS_DEFAULT_HUMIDITY_MAX);
    fprintf(out, "  -B BAT    Low battery limit, 0..100 whole number (default: %d)\n", ALERTS_DEFAULT_BATTERY_MIN);
    fprintf(out, "  -h        Show this help and exit\n");
    fprintf(out, "\n");
    fprintf(out, "Example:\n");
    fprintf(out, "  %s -H 192.168.1.100 -P 1883 -o monitor.log -T 35 -B 15\n", prog);
}

/* Fills cfg from argv, or keeps the defaults */
config_result_t config_parse(int argc, char *argv[], config_t *cfg)
{
    /* set the defaults */
    cfg->host = "localhost";
    cfg->port = 1883;
    cfg->log_path = NULL;

    cfg->thresholds.temp_max = ALERTS_DEFAULT_TEMP_MAX;
    cfg->thresholds.humidity_max = ALERTS_DEFAULT_HUMIDITY_MAX;
    cfg->thresholds.battery_min = ALERTS_DEFAULT_BATTERY_MIN;

    int opt;
    while ((opt = getopt(argc, argv, "H:P:o:hT:U:B:")) != -1)
    {
        switch (opt)
        {
        case 'H':
            cfg->host = optarg;
            break;
        case 'P':
            if (parse_int(optarg, 1, 65535, &cfg->port) != 0)
            {
                fprintf(stderr, "%s: invalid port '%s'\n", argv[0], optarg);
                print_usage(stderr, argv[0]);
                return CONFIG_ERROR;
            }
            break;
        case 'o':
            cfg->log_path = optarg;
            break;
        case 'T':
            if (parse_double(optarg, -50.0, 150.0, &cfg->thresholds.temp_max) != 0)
            {
                fprintf(stderr, "%s: invalid temperature limit '%s'\n", argv[0], optarg);
                print_usage(stderr, argv[0]);
                return CONFIG_ERROR;
            }
            break;
        case 'U':
            if (parse_double(optarg, 0.0, 100.0, &cfg->thresholds.humidity_max) != 0)
            {
                fprintf(stderr, "%s: invalid humidity limit '%s'\n", argv[0], optarg);
                print_usage(stderr, argv[0]);
                return CONFIG_ERROR;
            }
            break;
        case 'B':
            if (parse_int(optarg, 0, 100, &cfg->thresholds.battery_min) != 0)
            {
                fprintf(stderr, "%s: invalid battery limit '%s'\n", argv[0], optarg);
                print_usage(stderr, argv[0]);
                return CONFIG_ERROR;
            }
            break;
        case 'h':
            print_usage(stdout, argv[0]);
            return CONFIG_EXIT;
        default:
            print_usage(stderr, argv[0]);
            return CONFIG_ERROR;
        }
    }

    /* Words without a flag (e.g. "iot_monitor localhost") would be silently ignored */
    if (optind < argc)
    {
        fprintf(stderr, "%s: unexpected argument '%s'\n", argv[0], argv[optind]);
        print_usage(stderr, argv[0]);
        return CONFIG_ERROR;
    }

    return CONFIG_OK;
}
