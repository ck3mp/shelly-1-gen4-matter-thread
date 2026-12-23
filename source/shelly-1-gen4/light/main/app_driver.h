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

// app_driver.h
//
// The code every variant shares for the relay and temperature endpoints,
// and the functions each variant implements in variant.cpp.

#pragma once

#include <esp_err.h>
#include <esp_matter.h>

// Default attribute values used during initialization
#define DEFAULT_POWER false

typedef void *app_driver_handle_t;

// The endpoint whose OnOff attribute drives the relay. Set by
// variant_create_endpoints().
extern uint16_t relay_endpoint_id;

// The Temperature Sensor endpoint that publishes the die temperature.
extern uint16_t temperature_endpoint_id;

// Driver Update
//
// This API should be called to update the driver for the attribute being updated.
// This is usually called from the common `app_attribute_update_cb()`.
//
// @param[in] endpoint_id Endpoint ID of the attribute.
// @param[in] cluster_id Cluster ID of the attribute.
// @param[in] attribute_id Attribute ID of the attribute.
// @param[in] val Pointer to `esp_matter_attr_val_t`. Use appropriate elements as per the value type.
//
// @return ESP_OK on success.
// @return error in case of failure.
//
esp_err_t app_driver_attribute_update(app_driver_handle_t driver_handle, uint16_t endpoint_id, uint32_t cluster_id,
                                      uint32_t attribute_id, esp_matter_attr_val_t *val);

// Set the relay to the state of the OnOff attribute, as restored by Matter at power-on.
//
// If the relay refuses to turn on, the OnOff attribute is set to off to match.
// For relays that hold their state. Call once Matter has started.
//
// @return ESP_OK on success.
// @return error in case of failure.
esp_err_t app_driver_relay_restore(void);

// Toggle the OnOff attribute of the relay endpoint
//
// Used by the physical inputs. Queues the toggle on the Matter task and returns
// without waiting for it, so it is safe to call from any task, including the
// esp_timer task. Ignored until Matter has started.
//
// @return ESP_OK if the toggle was queued. The thermal lockout can still refuse it.
// @return error in case of failure.
esp_err_t app_driver_relay_toggle(void);

// Create the Temperature Sensor endpoint that thermal.cpp publishes to.
void app_driver_create_temperature_endpoint(esp_matter::node_t *node);

// ---------------------------------------------------------------------------
// Implemented by each variant in variant.cpp
// ---------------------------------------------------------------------------

// Create the endpoints and set relay_endpoint_id. Endpoint ids follow the
// order of creation, and paired controllers remember them: never reorder the
// endpoints of a released variant, and add new ones at the end.
void variant_create_endpoints(esp_matter::node_t *node);

// The OnOff attribute of the relay endpoint is about to change. Drive the
// relay through relay_set(). On an error the attribute keeps its old value.
// Runs with the Matter stack lock held.
esp_err_t variant_relay_update(bool on);

// Matter has started. Bring the relay, and anything else that is reported to
// controllers, in line with the restored attributes.
esp_err_t variant_matter_started(void);

// The debounced level of the SW terminal changed. Runs on the switch input
// task, possibly before Matter has started.
void variant_switch_changed(int level);
