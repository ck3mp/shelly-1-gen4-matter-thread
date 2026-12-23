//
// Copyright 2025-2026 AUTOMATOUS.IO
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

// version.h
//
// The version of the firmware, the same for every variant on every device.
// Change both lines for a release. The build and the packaging scripts read
// them from here too, and the build stops if the two do not agree.

#pragma once

#define CHIP_DEVICE_CONFIG_DEVICE_SOFTWARE_VERSION_STRING "3.0.0"
#define CHIP_DEVICE_CONFIG_DEVICE_SOFTWARE_VERSION        0x00030000
