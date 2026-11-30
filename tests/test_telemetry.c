#include <stdarg.h> /* cmocka.h needs these 4 first, in this order */
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdio.h>
#include <string.h>
#include "telemetry.h"

/* Builds a message from the 5 raw JSON values and parses it. */
static telemetry_result_t parse_fields(const char *id, const char *temp, const char *hum,
                                       const char *bat, const char *ts, telemetry_t *t)
{
    char json[512];
    snprintf(json, sizeof json,
             "{\"device_id\":%s,\"temperature\":%s,\"humidity\":%s,\"battery\":%s,\"timestamp\":%s}",
             id, temp, hum, bat, ts);
    return telemetry_parse(json, (int)strlen(json), t);
}

/* Parses a whole JSON string. */
static telemetry_result_t parse(const char *json, telemetry_t *t)
{
    return telemetry_parse(json, (int)strlen(json), t);
}

/* A full valid message is accepted and every field is copied. */
static void test_valid_message(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse_fields("\"sensor_01\"", "24.5", "56.2", "85", "1794301200", &t), TELEMETRY_OK);
    assert_string_equal(t.device_id, "sensor_01");
    assert_float_equal(t.temperature, 24.5, 0.001);
    assert_float_equal(t.humidity, 56.2, 0.001);
    assert_int_equal(t.battery, 85);
    assert_true(t.timestamp == 1794301200LL);
}

/* Broken, non-JSON and empty payloads are rejected. */
static void test_invalid_json(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse("{\"device_id\":\"x\",\"temperature\":20,", &t), TELEMETRY_ERR_JSON);
    assert_int_equal(parse("hello", &t), TELEMETRY_ERR_JSON);
    assert_int_equal(telemetry_parse(NULL, 0, &t), TELEMETRY_ERR_JSON);
}

/* Each missing field is reported. */
static void test_missing_fields(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse("{\"temperature\":20,\"humidity\":50,\"battery\":50,\"timestamp\":1}", &t), TELEMETRY_ERR_MISSING);
    assert_int_equal(parse("{\"device_id\":\"x\",\"humidity\":50,\"battery\":50,\"timestamp\":1}", &t), TELEMETRY_ERR_MISSING);
    assert_int_equal(parse("{\"device_id\":\"x\",\"temperature\":20,\"battery\":50,\"timestamp\":1}", &t), TELEMETRY_ERR_MISSING);
    assert_int_equal(parse("{\"device_id\":\"x\",\"temperature\":20,\"humidity\":50,\"timestamp\":1}", &t), TELEMETRY_ERR_MISSING);
    assert_int_equal(parse("{\"device_id\":\"x\",\"temperature\":20,\"humidity\":50,\"battery\":50}", &t), TELEMETRY_ERR_MISSING);
}

/* Field names are case-sensitive. */
static void test_case_sensitive_names(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse("{\"device_id\":\"x\",\"Temperature\":20,\"humidity\":50,\"battery\":50,\"timestamp\":1}", &t),
                     TELEMETRY_ERR_MISSING);
}

/* Wrong JSON types are rejected. */
static void test_wrong_types(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse_fields("42", "20", "50", "50", "1", &t), TELEMETRY_ERR_TYPE);
    assert_int_equal(parse_fields("\"x\"", "\"hot\"", "50", "50", "1", &t), TELEMETRY_ERR_TYPE);
    assert_int_equal(parse_fields("\"x\"", "20", "null", "50", "1", &t), TELEMETRY_ERR_TYPE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "true", "1", &t), TELEMETRY_ERR_TYPE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "50", "\"1\"", &t), TELEMETRY_ERR_TYPE);
}

/* Battery and timestamp must be whole numbers. */
static void test_whole_numbers(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse_fields("\"x\"", "20", "50", "85.0", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "85.5", "1", &t), TELEMETRY_ERR_TYPE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "85", "1.5", &t), TELEMETRY_ERR_TYPE);
}

/* Values exactly on the limits are accepted. */
static void test_limits_accepted(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse_fields("\"x\"", "-50", "50", "50", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "150", "50", "50", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "20", "0", "50", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "20", "100", "50", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "0", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "100", "1", &t), TELEMETRY_OK);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "50", "4102444800", &t), TELEMETRY_OK);
}

/* Values just outside the limits are rejected. */
static void test_limits_rejected(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse_fields("\"x\"", "-50.1", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "150.1", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "20", "-0.1", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "20", "100.1", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "-1", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "101", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "50", "0", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"x\"", "20", "50", "50", "4102444801", &t), TELEMETRY_ERR_RANGE);
}

/* device_id must be 1..63 characters. */
static void test_device_id_length(void **state)
{
    (void)state;
    telemetry_t t;
    char id[80];

    assert_int_equal(parse_fields("\"\"", "20", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);

    snprintf(id, sizeof id, "\"%063d\"", 0); /* 63 chars */
    assert_int_equal(parse_fields(id, "20", "50", "50", "1", &t), TELEMETRY_OK);
    assert_int_equal((int)strlen(t.device_id), 63);

    snprintf(id, sizeof id, "\"%064d\"", 0); /* 64 chars */
    assert_int_equal(parse_fields(id, "20", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);
}

/* device_id can't contain MQTT topic characters (it goes into the alert topic). */
static void test_device_id_topic_chars(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse_fields("\"a/b\"", "20", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"a+b\"", "20", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"a#b\"", "20", "50", "50", "1", &t), TELEMETRY_ERR_RANGE);
    assert_int_equal(parse_fields("\"sensor-01_a.b\"", "20", "50", "50", "1", &t), TELEMETRY_OK);
}

/* Only len bytes are read: MQTT payloads have no '\0' at the end. */
static void test_reads_only_len_bytes(void **state)
{
    (void)state;
    const char *json = "{\"device_id\":\"x\",\"temperature\":20,\"humidity\":50,\"battery\":50,\"timestamp\":1}";
    char buf[256];
    telemetry_t t;

    snprintf(buf, sizeof buf, "%sGARBAGE", json);
    assert_int_equal(telemetry_parse(buf, (int)strlen(json), &t), TELEMETRY_OK);
}

/* Extra fields are ignored. */
static void test_extra_fields_ignored(void **state)
{
    (void)state;
    telemetry_t t;

    assert_int_equal(parse("{\"device_id\":\"x\",\"temperature\":20,\"humidity\":50,\"battery\":50,"
                           "\"timestamp\":1,\"pressure\":1013}", &t),
                     TELEMETRY_OK);
}

/* On any error the output struct is left untouched. */
static void test_output_unchanged_on_error(void **state)
{
    (void)state;
    telemetry_t t;
    memset(&t, 0xAB, sizeof t);
    telemetry_t before = t;

    /* device_id and temperature are valid, battery is not: nothing may be copied */
    assert_int_equal(parse_fields("\"new_id\"", "20", "50", "500", "1", &t), TELEMETRY_ERR_RANGE);
    assert_memory_equal(&t, &before, sizeof t);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_valid_message),
        cmocka_unit_test(test_invalid_json),
        cmocka_unit_test(test_missing_fields),
        cmocka_unit_test(test_case_sensitive_names),
        cmocka_unit_test(test_wrong_types),
        cmocka_unit_test(test_whole_numbers),
        cmocka_unit_test(test_limits_accepted),
        cmocka_unit_test(test_limits_rejected),
        cmocka_unit_test(test_device_id_length),
        cmocka_unit_test(test_device_id_topic_chars),
        cmocka_unit_test(test_reads_only_len_bytes),
        cmocka_unit_test(test_extra_fields_ignored),
        cmocka_unit_test(test_output_unchanged_on_error),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
