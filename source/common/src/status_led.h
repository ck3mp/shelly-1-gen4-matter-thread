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

// status_led.h

#pragma once

#include <esp_err.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    LED_STATE_OFF,                  // LED off (idle, not advertising)
    LED_STATE_BLE_ADVERTISING,      // Rapid blink — uncommissioned, advertising
    LED_STATE_THREAD_CONNECTING,    // Slow blink — joining Thread network
    LED_STATE_THREAD_CONNECTED,     // Solid on — fully operational
    LED_STATE_FAULT,                // Very rapid blink — see status_led_set_fault()
    LED_STATE_IDENTIFY,             // Asymmetric blink — see status_led_start_identify()

} led_state_t;

// The LED shows the first of these that applies:
//   1. Identify, while a controller asks for it
//   2. Fault, while one is active
//   3. The connection state from status_led_set_state()
// Each is tracked separately, so a Thread event during Identify or a fault
// is not lost and shows once they end.

// Initialize the status LED system. Call once during boot.
esp_err_t status_led_init(void);

// The functions below are safe to call from any task and do not block.

// Set the connection state (off, advertising, connecting or connected).
void status_led_set_state(led_state_t state);

// Show or clear the fault pattern.
void status_led_set_fault(bool active);

// Blink the identify pattern until status_led_stop_identify().
void status_led_start_identify(void);

// Blink the identify pattern for duration_ms, then stop by itself. Used
// for Matter Identify effects, which have no stop callback.
void status_led_start_effect(uint32_t duration_ms);

// Stop the identify pattern, however it was started.
void status_led_stop_identify(void);
