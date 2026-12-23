//
// Copyright 2026 AUTOMATOUS.IO
// Portions derived from Espressif esp-matter examples,
// originally released into the public domain / CC0.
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

// app_driver.cpp

#include "app_driver.h"
#include "relay.h"

#include <common_macros.h>
#include <esp_log.h>
#include <platform/PlatformManager.h>

using namespace chip::app::Clusters;
using namespace esp_matter;
using namespace esp_matter::endpoint;

static const char *TAG = "app_driver";

uint16_t relay_endpoint_id = 0;
uint16_t temperature_endpoint_id = 0;

esp_err_t app_driver_attribute_update(app_driver_handle_t driver_handle, uint16_t endpoint_id, uint32_t cluster_id,
                                      uint32_t attribute_id, esp_matter_attr_val_t *val)
{
    if (endpoint_id == relay_endpoint_id && cluster_id == OnOff::Id && attribute_id == OnOff::Attributes::OnOff::Id) {
        return variant_relay_update(val->val.b);
    }
    return ESP_OK;
}

esp_err_t app_driver_relay_restore(void)
{
    esp_matter_attr_val_t val = esp_matter_invalid(NULL);

    // Hold the lock throughout, so a toggle or a command cannot land
    // between reading the attribute and setting the relay.
    lock::ScopedChipStackLock lock(portMAX_DELAY);

    attribute_t *attribute = attribute::get(relay_endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id);
    esp_err_t err = attribute::get_val(attribute, &val);
    if (err != ESP_OK) {
        return err;
    }

    err = relay_set(val.val.b);
    if (err != ESP_OK) {
        // Refused by the thermal lockout. Report the relay as off, since it is.
        val.val.b = false;
        attribute::update(relay_endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id, &val);
    }
    return err;
}

// Runs on the Matter task, which holds the stack lock, so no command can
// change the state between the read and the update.
static void relay_toggle_work(intptr_t arg)
{
    esp_matter_attr_val_t val = esp_matter_invalid(NULL);

    attribute_t *attribute = attribute::get(relay_endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id);
    esp_err_t err = attribute::get_val(attribute, &val);
    if (err == ESP_OK) {
        val.val.b = !val.val.b;
        // Drives the relay through app_driver_attribute_update(). Fails,
        // and leaves the attribute as it was, if the relay refuses.
        err = attribute::update(relay_endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id, &val);
    }

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Relay toggled %s", val.val.b ? "ON" : "OFF");
    } else {
        ESP_LOGW(TAG, "Relay not toggled: %s", esp_err_to_name(err));
    }
}

esp_err_t app_driver_relay_toggle(void)
{
    // The inputs are live before Matter starts, and the data model cannot
    // be updated until then.
    if (!esp_matter::is_started()) {
        ESP_LOGW(TAG, "Toggle ignored, Matter has not started yet");
        return ESP_ERR_INVALID_STATE;
    }
    if (chip::DeviceLayer::PlatformMgr().ScheduleWork(relay_toggle_work) != CHIP_NO_ERROR) {
        ESP_LOGE(TAG, "Toggle dropped, Matter event queue is full");
        return ESP_FAIL;
    }
    return ESP_OK;
}

void app_driver_create_temperature_endpoint(node_t *node)
{
    // Exposes the die temperature the thermal monitor already polls. Starts
    // null until the first reading; min/max are the -40 to 125°C the ESP32-C6
    // sensor driver can report.
    temperature_sensor::config_t config;
    config.temperature_measurement.measured_value = nullable<int16_t>();
    config.temperature_measurement.min_measured_value = -4000;
    config.temperature_measurement.max_measured_value = 12500;

    endpoint_t *endpoint = temperature_sensor::create(node, &config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(endpoint != nullptr, ESP_LOGE(TAG, "Failed to create temperature_sensor endpoint"));

    temperature_endpoint_id = endpoint::get_id(endpoint);
    ESP_LOGI(TAG, "Temperature sensor created with endpoint_id %d", temperature_endpoint_id);
}
