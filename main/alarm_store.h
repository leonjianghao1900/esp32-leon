#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "rtc_pcf85063.h"

typedef struct {
    uint8_t hour;
    uint8_t minute;
    uint8_t days_mask;
    bool enabled;
    uint8_t tone, volume;
} alarm_config_t;

esp_err_t alarm_store_init(void);
int alarm_match_index(const rtc_datetime_t *now);

#define CLOCK_COUNT 10
alarm_config_t alarm_at(int index);
esp_err_t alarm_put(int index,alarm_config_t value);
