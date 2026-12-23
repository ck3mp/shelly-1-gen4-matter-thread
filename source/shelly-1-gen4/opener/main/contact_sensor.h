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

// contact_sensor.h

#pragma once

#include <esp_matter.h>

// Matter Contact Sensor that reports the position of the SW terminal input.
//
// StateValue semantics (Matter): true = CLOSED (contact present),
// false = OPEN. CONTACT_CLOSED_LEVEL in app_priv.h sets which level of the
// input counts as closed.

// Create the Contact Sensor endpoint, seeded with the current position.
// Must be called after switch_input_init().
void contact_sensor_create_endpoint(esp_matter::node_t *node);

// Push the current position to the Boolean State cluster. Called on each
// debounced change, and once after Matter starts to publish the position at
// boot: the code-driven cluster needs an explicit setter call, the config
// seed does not reach it. Does nothing before Matter has started. Waits for
// the CHIP stack lock.
void contact_sensor_report(void);
