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

// board.h
//
// Pins of the Shelly 1 Gen4. Between devices running the same variant, only
// this file and CHIPProjectConfig.h differ in main/. docs/GPIO.md records
// how the pins were confirmed.

#pragma once

#include <driver/gpio.h>

// Mains-switching relay, active high. HIGH = energized, LOW = de-energized.
#define RELAY_GPIO          GPIO_NUM_5

// Onboard button, active low.
#define BUTTON_GPIO         GPIO_NUM_4
#define BUTTON_ACTIVE_LEVEL 0

// Status LED, active low.
#define STATUS_LED_GPIO     GPIO_NUM_15
#define LED_ON_LEVEL        0
#define LED_OFF_LEVEL       1

// SW terminal. The PCB has an external pull resistor on this pin, so the
// internal pulls must stay off. See switch_input.cpp.
#define SWITCH_INPUT_GPIO   GPIO_NUM_10
