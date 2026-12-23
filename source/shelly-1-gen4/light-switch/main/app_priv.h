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

// app_priv.h
//
// Compile-time constants of this variant.

#pragma once

// SWITCH_ON_IS_HIGH: maps the SW terminal level to the reported StateValue.
// SW closed reads HIGH; 0 reports a closed toggle as "open" on purpose,
// since HA renders contact sensors inverted (entity on = StateValue false).
// Confirmed on hardware: bridged SW shows ON in HA at 0.
#define SWITCH_ON_IS_HIGH 0

// The SW terminal level that the contact sensor reports as closed.
#define CONTACT_CLOSED_LEVEL (SWITCH_ON_IS_HIGH ? 1 : 0)

// Samples in a row, 10ms apart, before a new level of the SW terminal counts.
// See switch_input.cpp.
#define SWITCH_HIGH_SAMPLES 5
#define SWITCH_LOW_SAMPLES  5
