//
// Copyright 2026 AUTOMATOUS.IO
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

// thermal.cpp

#include "thermal.h"
#include "relay.h"
#include "status_led.h"

#include <stdlib.h>

#include <esp_log.h>
#include <esp_matter.h>
#include <esp_task_wdt.h>
#include <driver/temperature_sensor.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <platform/PlatformManager.h>

using namespace chip::app::Clusters;
using namespace esp_matter;
using chip::DeviceLayer::PlatformMgr;

// Defined in app_main.cpp. Used to know which Matter endpoint's OnOff
// attribute to update on thermal fault.
extern uint16_t light_endpoint_id;

// Defined in app_main.cpp. The Temperature Sensor endpoint that publishes
// the die temperature readings.
extern uint16_t temperature_endpoint_id;

static const char *TAG = "thermal";

// SAFETY: The cutoff must work even if the Matter stack has hung. Nothing
// on the path from reading the sensor to relay_set(false) may take the
// Matter stack lock or call attribute::update(), which waits for that lock
// with no timeout. Matter updates are queued with ScheduleWork() instead,
// after the relay has been dealt with.

// Trip threshold: sustained 75°C for 10 seconds.
// Selected to be well below safe operating limits while providing
// margin for transient peaks during high-load switching.
#define TEMP_TRIP_CELSIUS   75.0f
#define TEMP_SUSTAINED_MS   10000

// After a trip, the lockout holds until the temperature is below this.
// The gap to the trip threshold stops the relay cycling around it.
#define TEMP_CLEAR_CELSIUS  65.0f

// Polling interval for the monitor task. Must stay well under
// CONFIG_ESP_TASK_WDT_TIMEOUT_S, which resets the chip if polling stops.
#define TEMP_POLL_INTERVAL_MS 2000

// Consecutive failed readings before the sensor counts as lost.
#define TEMP_MAX_READ_FAILURES 3

// Smallest change worth a Thread report, in Matter units (0.01°C).
#define TEMP_REPORT_DELTA_CENTI 50

#define THERMAL_TASK_STACK_SIZE 4096

// Internal state. Written only by thermal_init() before the task starts,
// and by the task after that.
static temperature_sensor_handle_t temp_sensor = NULL;
static uint32_t over_temp_ms = 0;
static int read_failures = 0;
static bool off_report_pending = false;

// Either one blocks the relay from turning on. sensor_fault starts true:
// until a reading succeeds there is no overtemp protection.
static volatile bool sensor_fault = true;
static volatile bool over_temp_fault = false;

// Call after setting the fault flag, so relay_set(true) is already refused
// when the relay goes off.
static void force_relay_off(void)
{
    relay_set(false);
    off_report_pending = true;
}

static void check_temperature(float temp)
{
    read_failures = 0;
    if (sensor_fault) {
        sensor_fault = false;
        ESP_LOGI(TAG, "Temperature sensor OK, %.1f C", temp);
    }

    if (over_temp_fault) {
        if (temp < TEMP_CLEAR_CELSIUS) {
            ESP_LOGW(TAG, "Thermal fault cleared, temp: %.1f C", temp);
            over_temp_fault = false;
            over_temp_ms = 0;
        }
        return;
    }

    if (temp > TEMP_TRIP_CELSIUS) {
        over_temp_ms += TEMP_POLL_INTERVAL_MS;
        // More than, because the first hot reading only starts the clock.
        if (over_temp_ms > TEMP_SUSTAINED_MS) {
            ESP_LOGE(TAG, "Thermal fault, temp: %.1f C, forcing relay off", temp);
            over_temp_fault = true;
            force_relay_off();
        }
    } else if (temp < TEMP_CLEAR_CELSIUS) {
        over_temp_ms = 0;
    } else if (over_temp_ms > 0) {
        // Just under the threshold. Count down at half speed, so hovering
        // around 75°C still trips but an isolated peak is forgotten.
        over_temp_ms -= TEMP_POLL_INTERVAL_MS / 2;
    }
}

static void check_read_failure(esp_err_t err)
{
    if (sensor_fault) {
        return;
    }

    read_failures++;
    ESP_LOGW(TAG, "Temperature read failed (%d of %d): %s", read_failures,
             TEMP_MAX_READ_FAILURES, esp_err_to_name(err));
    if (read_failures >= TEMP_MAX_READ_FAILURES) {
        ESP_LOGE(TAG, "Temperature sensor lost, forcing relay off");
        sensor_fault = true;
        force_relay_off();
    }
}

// The two functions below run on the Matter task.
static void report_off_work(intptr_t arg)
{
    esp_matter_attr_val_t val = esp_matter_bool(false);
    attribute::update(light_endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id, &val);
}

static void report_temperature_work(intptr_t centi)
{
    esp_matter_attr_val_t val = esp_matter_nullable_int16((int16_t)centi);
    attribute::update(temperature_endpoint_id, TemperatureMeasurement::Id,
                      TemperatureMeasurement::Attributes::MeasuredValue::Id, &val);
}

// Tell connected ecosystems that a fault turned the light off. If the work
// cannot be queued, it stays pending and the next poll tries again.
static void report_relay_off(void)
{
    if (off_report_pending && PlatformMgr().ScheduleWork(report_off_work) == CHIP_NO_ERROR) {
        off_report_pending = false;
    }
}

// Publish to the Temperature Sensor endpoint in Matter units (0.01°C).
// Only on a change of 0.5°C or more, so a steady temperature does not
// generate a Thread report every poll.
static void report_temperature(float temp)
{
    static int last_reported_centi = INT16_MIN;
    int centi = (int)(temp * 100.0f);
    if (abs(centi - last_reported_centi) < TEMP_REPORT_DELTA_CENTI) {
        return;
    }
    if (PlatformMgr().ScheduleWork(report_temperature_work, centi) == CHIP_NO_ERROR) {
        last_reported_centi = centi;
    }
}

static void thermal_check(void)
{
    // Relay first. See SAFETY above.
    float temp = 0;
    esp_err_t err = temperature_sensor_get_celsius(temp_sensor, &temp);
    if (err == ESP_OK) {
        ESP_LOGD(TAG, "Board temp: %.1f C", temp);
        check_temperature(temp);
    } else {
        check_read_failure(err);
    }

    status_led_set_fault(thermal_is_faulted());

    // Work can only be queued once Matter has started. A fault raised
    // before that stays pending until then.
    if (esp_matter::is_started()) {
        report_relay_off();
        if (err == ESP_OK) {
            report_temperature(temp);
        }
    }
}

static void thermal_monitor_task(void *arg)
{
    // Reset the chip if this task ever stops polling, instead of leaving
    // the relay on with no cutoff.
    esp_err_t err = esp_task_wdt_add(NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to subscribe to the task watchdog: %s", esp_err_to_name(err));
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(TEMP_POLL_INTERVAL_MS));
        thermal_check();
        esp_task_wdt_reset();
    }
}

static esp_err_t start_monitor(void)
{
    // The driver picks the measuring range that fits this best, and moves
    // to another by itself if readings leave it.
    temperature_sensor_config_t temp_cfg = {
        .range_min = 20,
        .range_max = 100,
    };
    esp_err_t err = temperature_sensor_install(&temp_cfg, &temp_sensor);
    if (err != ESP_OK) {
        return err;
    }
    err = temperature_sensor_enable(temp_sensor);
    if (err != ESP_OK) {
        return err;
    }

    // Take the first reading here, so a healthy sensor has already cleared
    // sensor_fault when Matter restores the light's power-on state.
    thermal_check();
    if (sensor_fault) {
        ESP_LOGW(TAG, "No temperature reading yet, relay locked off until there is one");
    }

    if (xTaskCreate(thermal_monitor_task, "thermal_monitor",
                    THERMAL_TASK_STACK_SIZE, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t thermal_init(void)
{
    esp_err_t err = start_monitor();
    if (err != ESP_OK) {
        // Nothing is watching the temperature, so keep the relay off.
        sensor_fault = true;
        relay_set(false);
        status_led_set_fault(true);
        ESP_LOGE(TAG, "Thermal monitor failed to start, relay locked off: %s",
                 esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "Thermal monitor initialized (trip: %.1f C sustained %dms, clear: %.1f C)",
             TEMP_TRIP_CELSIUS, TEMP_SUSTAINED_MS, TEMP_CLEAR_CELSIUS);
    return ESP_OK;
}

bool thermal_is_faulted(void)
{
    return sensor_fault || over_temp_fault;
}
