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

// GPIO level of the SW terminal while the push button is held. The
// light-switch variant documents that a closed SW reads HIGH on this board.
// If this turns out to be inverted on some hardware, each push still toggles
// exactly once, just on release instead of on press.
#define SWITCH_PRESSED_LEVEL 1

// Samples in a row, 10ms apart, before a new level of the SW terminal counts.
// See switch_input.cpp.
//   - Press (HIGH): short, so quick taps count. Pushes of more than 30ms
//     always do.
//   - Release (LOW): longer, because the next press is only accepted after
//     it, and contacts that bounce as they open would otherwise count as a
//     second push.
#define SWITCH_HIGH_SAMPLES 3
#define SWITCH_LOW_SAMPLES  5
