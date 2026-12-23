//
// Copyright 2026 AUTOMATOUS.IO
// Portions derived from Espressif esp-matter examples,
// originally released into the public domain / CC0.
//
// Detached relay support (the SW input drives a Matter binding instead of the
// local relay) contributed by Tomas McGuinness (https://github.com/tomasmcguinness).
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
// What makes this the Light Switch variant. app_priv.h holds its constants, and
// source/common the code it shares with the other variants.
//
// A Matter On/Off Plug-in Unit with a latching relay, detached from the SW
// terminal.
// Flipping the wall switch sends a Toggle command to the devices bound to the
// On/Off Light Switch endpoint, and a contact sensor reports its position.

#include "app_driver.h"
#include "contact_sensor.h"
#include "relay.h"

#include <inttypes.h>

#include <common_macros.h>
#include <esp_log.h>
#include <esp_matter_client.h>

using namespace chip::app::Clusters;
using namespace esp_matter;
using namespace esp_matter::endpoint;

static const char *TAG = "variant";

static uint16_t switch_endpoint_id = 0;

// Invoked by the binding manager once the bound peer's CASE session is ready.
// This is where the queued command is actually put on the wire.
static void send_command_success_callback(void *context, const ConcreteCommandPath &command_path,
                                          const chip::app::StatusIB &status, TLVReader *response_data)
{
    ESP_LOGI(TAG, "Bound command sent successfully");
}

static void send_command_failure_callback(void *context, CHIP_ERROR error)
{
    ESP_LOGE(TAG, "Bound command send failed: %" CHIP_ERROR_FORMAT, error.Format());
}

// Unicast binding callback: build and send the invoke command to the bound peer.
static void bound_command_callback(client::peer_device_t *peer_device, client::request_handle_t *req_handle,
                                   void *priv_data)
{
    if (req_handle->type != esp_matter::client::INVOKE_CMD) {
        return;
    }
    if (req_handle->command_path.mClusterId != OnOff::Id) {
        ESP_LOGE(TAG, "Unsupported cluster 0x%08" PRIx32 " for bound command", req_handle->command_path.mClusterId);
        return;
    }
    // OnOff Toggle/On/Off take no fields, so the command data is an empty object.
    const char *command_data_str = "{}";
    client::interaction::invoke::send_request(NULL, peer_device, req_handle->command_path, command_data_str,
                                              send_command_success_callback, send_command_failure_callback,
                                              chip::NullOptional);
}

// Group binding callback: send the command to the bound group.
static void bound_group_command_callback(uint8_t fabric_index, client::request_handle_t *req_handle, void *priv_data)
{
    if (req_handle->type != esp_matter::client::INVOKE_CMD) {
        return;
    }
    if (req_handle->command_path.mClusterId != OnOff::Id) {
        ESP_LOGE(TAG, "Unsupported cluster 0x%08" PRIx32 " for bound group command", req_handle->command_path.mClusterId);
        return;
    }
    const char *command_data_str = "{}";
    client::interaction::invoke::send_group_request(fabric_index, req_handle->command_path, command_data_str);
}

void variant_create_endpoints(node_t *node)
{
    // Register the binding dispatch callbacks. Without these, client::cluster_update()
    // resolves the bound peer and opens a CASE session but never emits the command.
    client::set_request_callback(bound_command_callback, bound_group_command_callback, NULL);

    // The On/Off Plug-in Unit is connected to the Shelly's relay. Not an On/Off
    // Light: Apple Home shows those as a light only, while a plug can be
    // displayed as a light, a fan or an outlet, whatever the relay switches.
    on_off_plug_in_unit::config_t relay_config;
    relay_config.on_off.on_off = DEFAULT_POWER;
    endpoint_t *relay_endpoint = on_off_plug_in_unit::create(node, &relay_config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(relay_endpoint != nullptr, ESP_LOGE(TAG, "Failed to create on_off_plug_in_unit endpoint"));

    relay_endpoint_id = endpoint::get_id(relay_endpoint);
    ESP_LOGI(TAG, "Relay created with endpoint_id %d", relay_endpoint_id);

    // The On/Off Light Switch is connected to the Shelly's SW input.
    on_off_light_switch::config_t switch_config;
    endpoint_t *switch_endpoint = on_off_light_switch::create(node, &switch_config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(switch_endpoint != nullptr, ESP_LOGE(TAG, "Failed to create on_off_light_switch endpoint"));

    switch_endpoint_id = endpoint::get_id(switch_endpoint);
    ESP_LOGI(TAG, "Switch created with endpoint_id %d", switch_endpoint_id);

    app_driver_create_temperature_endpoint(node);

    // Mirrors the wall toggle position, which detached mode otherwise hides
    // from controllers.
    contact_sensor_create_endpoint(node);
}

// Latching: the relay follows the attribute.
esp_err_t variant_relay_update(bool on)
{
    return relay_set(on);
}

esp_err_t variant_matter_started(void)
{
    esp_err_t err = app_driver_relay_restore();
    contact_sensor_report();
    return err;
}

static void send_bound_toggle(void)
{
    client::request_handle_t req_handle;
    req_handle.type = esp_matter::client::INVOKE_CMD;
    req_handle.command_path.mClusterId = OnOff::Id;
    req_handle.command_path.mCommandId = OnOff::Commands::Toggle::Id;

    lock::ScopedChipStackLock lock(portMAX_DELAY);
    esp_err_t err = client::cluster_update(switch_endpoint_id, &req_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to send Toggle to the bound devices: %s", esp_err_to_name(err));
    }
}

// Every flip sends a Toggle, whichever way the switch goes. The local relay
// is not involved.
void variant_switch_changed(int level)
{
    // Bindings cannot be used before Matter has started. The position is
    // reported by variant_matter_started() in that case.
    if (!esp_matter::is_started()) {
        ESP_LOGW(TAG, "Switch flip ignored, Matter has not started yet");
        return;
    }
    send_bound_toggle();
    contact_sensor_report();
}
