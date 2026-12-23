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

// contact_sensor.cpp

#include "contact_sensor.h"
#include "app_priv.h"
#include "switch_input.h"

#include <common_macros.h>
#include <esp_log.h>

// BooleanState StateValue is read-only / internally managed, so it must be
// updated via the cluster setter, not attribute::update().
#include <clusters/boolean_state/integration.h>

using namespace chip::app::Clusters;
using namespace esp_matter;
using namespace esp_matter::endpoint;

static const char *TAG = "contact_sensor";

static uint16_t contact_sensor_endpoint_id = 0;

static bool is_closed(void)
{
    return switch_input_level() == CONTACT_CLOSED_LEVEL;
}

void contact_sensor_create_endpoint(node_t *node)
{
    contact_sensor::config_t config;
    config.boolean_state.state_value = is_closed();

    endpoint_t *endpoint = contact_sensor::create(node, &config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(endpoint != nullptr, ESP_LOGE(TAG, "Failed to create contact_sensor endpoint"));

    contact_sensor_endpoint_id = endpoint::get_id(endpoint);
    ESP_LOGI(TAG, "Contact sensor created with endpoint_id %d", contact_sensor_endpoint_id);
}

void contact_sensor_report(void)
{
    // The variant reports the position itself once Matter has started, so
    // a change before that is not lost.
    if (!esp_matter::is_started()) {
        return;
    }

    // Read the position only once the lock is held. Two tasks call this,
    // and a value read before waiting could overwrite a newer one.
    // SetStateValue() updates the attribute and emits the report.
    lock::ScopedChipStackLock lock(portMAX_DELAY);
    auto *cluster = BooleanState::FindClusterOnEndpoint(contact_sensor_endpoint_id);
    if (cluster == nullptr) {
        ESP_LOGE(TAG, "BooleanState cluster not found on endpoint %u", contact_sensor_endpoint_id);
        return;
    }
    bool closed = is_closed();
    cluster->SetStateValue(closed);
    ESP_LOGI(TAG, "Contact state updated: %s", closed ? "CLOSED" : "OPEN");
}
