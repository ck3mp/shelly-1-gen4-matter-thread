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

// button.cpp

#include "button.h"
#include "app_priv.h"

#include <esp_log.h>
#include <driver/gpio.h>
#include <button_gpio.h>
#include <iot_button.h>

static const char *TAG = "button";

// Shelly 1 Gen4 onboard button is on GPIO4, active low.
#define BUTTON_GPIO         GPIO_NUM_4
#define BUTTON_ACTIVE_LEVEL 0

// How long to hold the button for a factory reset, as documented in
// docs/FLASHING.md. Set here and not with CONFIG_BUTTON_LONG_PRESS_TIME_MS,
// which only accepts up to 5000: anything higher is silently replaced by
// the 1500 default.
#define FACTORY_RESET_HOLD_MS 10000

// Runs on the esp_timer task, so it must not block.
static void button_toggle_cb(void *arg, void *data)
{
    ESP_LOGI(TAG, "Toggle button pressed");
    app_driver_light_toggle();
}

shelly_button_handle_t button_init(void)
{
    button_handle_t handle = NULL;
    const button_config_t btn_cfg = {
        .long_press_time = FACTORY_RESET_HOLD_MS,
    };

    const button_gpio_config_t btn_gpio_cfg = {
        .gpio_num = BUTTON_GPIO,
        .active_level = BUTTON_ACTIVE_LEVEL,
    };

    esp_err_t err = iot_button_new_gpio_device(&btn_cfg, &btn_gpio_cfg, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create button device: %s", esp_err_to_name(err));
        return NULL;
    }

    err = iot_button_register_cb(handle, BUTTON_PRESS_DOWN, NULL, button_toggle_cb, NULL);
    if (err != ESP_OK) {
        // Carry on: the handle still works for factory reset.
        ESP_LOGE(TAG, "Failed to register toggle callback: %s", esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "Button initialized on GPIO%d", BUTTON_GPIO);
    return (shelly_button_handle_t)handle;
}
