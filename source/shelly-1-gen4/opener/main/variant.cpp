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
// What makes this the Opener variant. This file and app_priv.h are the only
// ones in main/ that differ between variants of the same device, apart from
// the name and version in CHIPProjectConfig.h. Keep the rest identical.
//
// A Matter On/Off Plug-in Unit (presents as a switch, not a light) whose relay
// gives a momentary pulse, and a Contact Sensor for the door. The SW terminal
// is the reed/limit switch of the door, not a wall toggle.
//
// SAFETY: The relay must never stay energized longer than one pulse.
//   - It is only energized once the timer that releases it is running.
//   - The timer releases it without waiting for the Matter stack.
//   - Nothing energizes it at power-on, whatever state Matter restores.

#include "app_driver.h"
#include "app_priv.h"
#include "contact_sensor.h"
#include "relay.h"

#include <common_macros.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <platform/PlatformManager.h>

using namespace chip::app::Clusters;
using namespace esp_matter;
using namespace esp_matter::endpoint;

static const char *TAG = "variant";

#define OPENER_PULSE_US ((uint64_t)OPENER_PULSE_MS * 1000)

// Releases the relay. Armed only on the Matter task, by variant_relay_update().
static esp_timer_handle_t pulse_timer = nullptr;

void variant_create_endpoints(node_t *node)
{
    on_off_plug_in_unit::config_t config;
    config.on_off.on_off = DEFAULT_POWER;
    endpoint_t *endpoint = on_off_plug_in_unit::create(node, &config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(endpoint != nullptr, ESP_LOGE(TAG, "Failed to create on_off_plug_in_unit endpoint"));

    relay_endpoint_id = endpoint::get_id(endpoint);
    ESP_LOGI(TAG, "Opener relay created with endpoint_id %d", relay_endpoint_id);

    contact_sensor_create_endpoint(node);
    app_driver_create_temperature_endpoint(node);
}

// Return the OnOff attribute to off after a pulse. Runs with the Matter stack
// lock held.
static void report_off_work(intptr_t arg)
{
    // A new pulse can have started since this was queued. Its own timer
    // reports it.
    if (pulse_timer != nullptr && esp_timer_is_active(pulse_timer)) {
        return;
    }
    esp_matter_attr_val_t val = esp_matter_bool(false);
    attribute::update(relay_endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id, &val);
}

// Runs on the esp_timer task.
static void pulse_timer_cb(void *arg)
{
    // SAFETY: Release the relay first, and directly. attribute::update()
    // waits for the Matter stack lock with no timeout, so going through it
    // would hold the relay energized for as long as the stack is stalled.
    relay_set(false);

    if (chip::DeviceLayer::PlatformMgr().ScheduleWork(report_off_work) != CHIP_NO_ERROR) {
        // The queue is full. Try again after another pulse length, because
        // an attribute left on would make the next trigger do nothing.
        esp_timer_start_once(pulse_timer, OPENER_PULSE_US);
    }
}

static esp_err_t pulse_timer_arm(void)
{
    if (pulse_timer == nullptr) {
        const esp_timer_create_args_t args = {
            .callback = pulse_timer_cb,
            .name = "opener_pulse",
        };
        esp_err_t err = esp_timer_create(&args, &pulse_timer);
        if (err != ESP_OK) {
            return err;
        }
    }

    // Restart cleanly if a previous pulse is still pending. A stop on a timer
    // that is not running returns an error that is expected here, so only the
    // start result determines whether the auto-off is actually armed.
    esp_timer_stop(pulse_timer);
    return esp_timer_start_once(pulse_timer, OPENER_PULSE_US);
}

esp_err_t variant_relay_update(bool on)
{
    if (!on) {
        return relay_set(false);
    }

    // Matter applies the StartUpOnOff setting while it starts. A door must
    // not move because the power came back.
    if (!esp_matter::is_started()) {
        ESP_LOGW(TAG, "Trigger ignored, Matter has not started yet");
        return ESP_ERR_INVALID_STATE;
    }

    // Never assert the trigger unless its release is already guaranteed. Arm
    // the auto-off first and energize only if it armed, so a relay that cannot
    // schedule its own release never closes at all. Prevents the fail-open
    // reported in #11.
    esp_err_t err = pulse_timer_arm();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Pulse auto-off unavailable, relay not energized: %s", esp_err_to_name(err));
        return err;
    }

    err = relay_set(true);
    if (err != ESP_OK) {
        // Refused by the thermal lockout. Cancel the pending auto-off so it
        // does not fire a stray off later.
        esp_timer_stop(pulse_timer);
    }
    return err;
}

esp_err_t variant_matter_started(void)
{
    // The OnOff attribute survives a power cut, so it is still on if the power
    // went during a pulse. relay_init() has already released the relay, so
    // only the attribute has to follow.
    {
        lock::ScopedChipStackLock lock(portMAX_DELAY);
        report_off_work(0);
    }
    contact_sensor_report();
    return ESP_OK;
}

// The door moved.
void variant_switch_changed(int level)
{
    contact_sensor_report();
}
