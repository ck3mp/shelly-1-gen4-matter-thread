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

// thermal.h

#pragma once

#include <esp_err.h>
#include <stdbool.h>

// Initialize the thermal monitor.
//
// Configures the ESP32-C6 internal temperature sensor, takes a first
// reading, and spawns a background task that polls the temperature every
// 2 seconds. Readings are published to the Matter Temperature Sensor
// endpoint.
//
// There are two faults:
//   - Overtemp: the board exceeds 75°C sustained for 10 seconds. Clears
//     when the temperature drops below 65°C.
//   - Sensor: the temperature cannot be read, because the sensor or the
//     task did not start or 3 readings in a row failed. Clears on the next
//     good reading. Also active from boot until the first good reading.
//
// On either fault, the thermal monitor will:
//   1. Set the thermal fault flag, blocking further relay-on commands
//      until the fault clears (no manual reset needed).
//   2. Drive the relay off (via relay_set(false)).
//   3. Show the fault pattern on the status LED.
//   4. Update the Matter OnOff attribute to reflect the off state.
//
// Steps 1 to 3 do not depend on the Matter stack. When the fault clears,
// the relay stays off until it is next turned on.
//
// Must be called after status_led_init() and relay_init().
//
// Returns ESP_OK on success. On an error, the relay is locked off until
// the next boot.
esp_err_t thermal_init(void);

// Returns true while either thermal fault is active. Used by relay control
// code to refuse turn-on requests.
//
// Safe to call from any task.
bool thermal_is_faulted(void);
