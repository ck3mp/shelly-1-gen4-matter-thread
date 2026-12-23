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

// relay.cpp

#include "relay.h"
#include "thermal.h"

#include <esp_log.h>
#include <esp_system.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>

// SAFETY: This module is the single point of relay control. See relay.h
// for the full safety invariant and contributor convention. Briefly:
//   - relay_init() drives the GPIO LOW before and after configuring it
//     as output. Do not reorder.
//   - relay_set(true) is gated by thermal_is_faulted(). Do not bypass.
//   - relay_set(false) is always allowed. Do not gate it.

static const char *TAG = "relay";

// Shelly 1 Gen4 mains-switching relay is on GPIO5, active high.
// HIGH = energized, LOW = de-energized.
#define RELAY_GPIO  GPIO_NUM_5

// Makes the lockout check and the GPIO write in relay_set() one step.
// Without it, a turn-on that passed the check could still drive the relay
// HIGH after a thermal fault, raised in between, had already driven it LOW.
static portMUX_TYPE relay_lock = portMUX_INITIALIZER_UNLOCKED;

// Runs inside esp_restart(). A software reset does not reset the GPIO, so
// without this an energized relay would stay on until relay_init() runs on
// the next boot. Not called on a panic; see relay.h.
static void relay_shutdown(void)
{
    gpio_set_level(RELAY_GPIO, 0);
}

esp_err_t relay_init(void)
{
    // SAFETY: After a software reset or panic the pin can still be an
    // output driven HIGH. Clear the level first so the relay drops now,
    // and so enabling the output below can never pulse it.
    gpio_set_level(RELAY_GPIO, 0);

    gpio_config_t relay_cfg = {
        .pin_bit_mask = (1ULL << RELAY_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&relay_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure relay GPIO: %s", esp_err_to_name(err));
        return err;
    }

    // SAFETY: Drive the relay LOW as the first action after output
    // configuration. This enforces the safe-low boot invariant
    // documented in relay.h.
    err = gpio_set_level(RELAY_GPIO, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to drive relay low: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_register_shutdown_handler(relay_shutdown);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register shutdown handler: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "Relay initialized on GPIO%d (de-energized)", RELAY_GPIO);
    return ESP_OK;
}

esp_err_t relay_set(bool power)
{
    // SAFETY: Refuse turn-on while thermal lockout is active. Turn-off
    // is always allowed. The safe direction is never blocked.
    portENTER_CRITICAL(&relay_lock);
    bool blocked = power && thermal_is_faulted();
    esp_err_t err = blocked ? ESP_ERR_INVALID_STATE
                            : gpio_set_level(RELAY_GPIO, power ? 1 : 0);
    portEXIT_CRITICAL(&relay_lock);

    if (blocked) {
        ESP_LOGW(TAG, "Thermal fault active, relay turn-on blocked");
    } else {
        ESP_LOGI(TAG, "Relay set: %s", power ? "ON" : "OFF");
    }
    return err;
}
