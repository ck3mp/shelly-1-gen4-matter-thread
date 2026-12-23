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

// variant.cpp
//
// What makes this the Light Momentary variant. This file and app_priv.h are the only
// ones in main/ that differ between variants of the same device, apart from
// the name and version in CHIPProjectConfig.h. Keep the rest identical.
//
// A Matter On/Off Light with a latching relay. The SW terminal is for a
// momentary push button, as in the stock Shelly "Momentary" input mode: every
// push toggles the light once. A latching rocker switch would only toggle it
// on every second flip; use the light variant for those.

#include "app_driver.h"
#include "app_priv.h"
#include "relay.h"

#include <common_macros.h>
#include <esp_log.h>

using namespace esp_matter;
using namespace esp_matter::endpoint;

static const char *TAG = "variant";

void variant_create_endpoints(node_t *node)
{
    on_off_light::config_t config;
    config.on_off.on_off = DEFAULT_POWER;
    endpoint_t *endpoint = on_off_light::create(node, &config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(endpoint != nullptr, ESP_LOGE(TAG, "Failed to create on_off_light endpoint"));

    relay_endpoint_id = endpoint::get_id(endpoint);
    ESP_LOGI(TAG, "Light created with endpoint_id %d", relay_endpoint_id);

    app_driver_create_temperature_endpoint(node);
}

// Latching: the relay follows the attribute.
esp_err_t variant_relay_update(bool on)
{
    return relay_set(on);
}

esp_err_t variant_matter_started(void)
{
    return app_driver_relay_restore();
}

// Toggle on the press and ignore the release.
void variant_switch_changed(int level)
{
    if (level == SWITCH_PRESSED_LEVEL) {
        app_driver_relay_toggle();
    }
}
