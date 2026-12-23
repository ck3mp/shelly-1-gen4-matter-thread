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

// switch_input.cpp

#include "switch_input.h"

#include <esp_log.h>
#include <esp_matter.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

using namespace chip::app::Clusters;
using namespace esp_matter;

static const char *TAG = "switch_input";

// Defined in app_main.cpp. Used to know which Matter endpoint's OnOff
// attribute to toggle when the switch input fires.
extern uint16_t light_endpoint_id;

// Shelly 1 Gen4 wall switch input.
//
// HARDWARE NOTE: GPIO_PULLUP_DISABLE and GPIO_PULLDOWN_DISABLE are
// required. The Shelly PCB has an external pull resistor on GPIO10.
// Enabling either internal pull will fight the external circuit and
// prevent the ISR from firing. Do not "fix" this by adding a pull.
#define SWITCH_INPUT_GPIO   GPIO_NUM_10
#define DEBOUNCE_MS         50
#define QUEUE_DEPTH         10
#define TASK_STACK_SIZE     4096
#define TASK_PRIORITY       10

// GPIO level while the momentary button is held. The light-switch variant
// documents that a closed SW reads HIGH on this board. If this turns out
// to be inverted on some hardware, each push still toggles exactly once,
// just on release instead of on press.
#define SWITCH_PRESSED_LEVEL    1

// A momentary button changes the input twice per push, so an edge alone
// cannot say whether it was a press or a release. Each edge instead
// starts a polling pass that tracks the debounced level.
//
// A level change is accepted after CONFIRM_SAMPLES consecutive samples
// agree, which rejects single-sample contact bounce but still catches a
// quick tap. Polling stops once the input has held one level for a full
// debounce window. MAX_POLL_SAMPLES caps a pass so a noisy input cannot
// keep the task polling forever; any later edge starts a new pass.
#define SAMPLE_MS               10
#define CONFIRM_SAMPLES         2
#define STABLE_SAMPLES          (DEBOUNCE_MS / SAMPLE_MS)
#define MAX_POLL_SAMPLES        (2000 / SAMPLE_MS)

// At least one tick, whatever CONFIG_FREERTOS_HZ is set to.
#define SAMPLE_TICKS            ((pdMS_TO_TICKS(SAMPLE_MS) > 0) ? pdMS_TO_TICKS(SAMPLE_MS) : 1)

// Debounced level of the input as of the end of the last poll pass.
// Seeded at init so a button held during boot does not toggle the relay.
static int last_stable_level = 0;

// ISR-to-task communication queue. Written by the ISR (FromISR),
// read by the task. File-static so the ISR can reach it.
static QueueHandle_t switch_evt_queue = nullptr;

static void IRAM_ATTR switch_input_isr(void *arg)
{
    uint32_t gpio_num = SWITCH_INPUT_GPIO;
    xQueueSendFromISR(switch_evt_queue, &gpio_num, nullptr);
}

// Toggle the Matter OnOff attribute. The attribute update triggers the
// standard callback path which drives the relay via relay_set().
static void toggle_light(void)
{
    uint16_t endpoint_id = light_endpoint_id;
    uint32_t cluster_id = OnOff::Id;
    uint32_t attribute_id = OnOff::Attributes::OnOff::Id;

    attribute_t *attribute = attribute::get(endpoint_id, cluster_id, attribute_id);
    esp_matter_attr_val_t val = esp_matter_invalid(nullptr);
    attribute::get_val(attribute, &val);
    val.val.b = !val.val.b;
    attribute::update(endpoint_id, cluster_id, attribute_id, &val);
}

// Run one debounce pass after an edge. Toggles the relay once for each
// confirmed released-to-pressed transition, and ignores releases.
static void poll_pass(void)
{
    uint32_t io_num;

    // Drain now, not after polling. Edges that arrive while this pass
    // runs stay queued and trigger one more pass, so a press that lands
    // just after the final sample is never lost.
    while (xQueueReceive(switch_evt_queue, &io_num, 0) == pdTRUE) {}

    int state = last_stable_level;
    int differing = 0;
    int stable = 0;

    for (int i = 0; i < MAX_POLL_SAMPLES && stable < STABLE_SAMPLES; i++) {
        vTaskDelay(SAMPLE_TICKS);
        int level = gpio_get_level(SWITCH_INPUT_GPIO);

        if (level == state) {
            differing = 0;
            stable++;
            continue;
        }

        stable = 0;
        if (++differing < CONFIRM_SAMPLES) {
            continue;
        }

        state = level;
        differing = 0;
        if (state == SWITCH_PRESSED_LEVEL) {
            toggle_light();
            ESP_LOGI(TAG, "Momentary press toggled relay");
        } else {
            ESP_LOGD(TAG, "Momentary release ignored");
        }
    }

    last_stable_level = state;
}

static void switch_input_task(void *arg)
{
    while (true) {
        uint32_t io_num;
        if (xQueueReceive(switch_evt_queue, &io_num, portMAX_DELAY)) {
            poll_pass();
        }
    }
}

esp_err_t switch_input_init(void)
{
    // Configure GPIO10 as edge-interrupt input. See HARDWARE NOTE above
    // for why both internal pulls are disabled. Configured before the
    // task starts so the idle level can be seeded from it.
    gpio_config_t switch_cfg = {
        .pin_bit_mask = (1ULL << SWITCH_INPUT_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&switch_cfg);

    last_stable_level = gpio_get_level(SWITCH_INPUT_GPIO);

    // Create the ISR-to-task communication queue and the task that
    // services it. The task must exist before the ISR can fire
    // (otherwise events queue up with no consumer), so we create them
    // in this order.
    switch_evt_queue = xQueueCreate(QUEUE_DEPTH, sizeof(uint32_t));
    xTaskCreate(switch_input_task, "switch_input", TASK_STACK_SIZE,
                nullptr, TASK_PRIORITY, nullptr);

    // Install the GPIO ISR service. ESP_ERR_INVALID_STATE means it was
    // already installed by another module (the Matter stack or
    // iot_button via button.cpp), which is fine — we share a single
    // ISR service across the whole app.
    esp_err_t isr_err = gpio_install_isr_service(0);
    if (isr_err != ESP_OK && isr_err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to install ISR service: %d", isr_err);
    }

    esp_err_t handler_err = gpio_isr_handler_add(SWITCH_INPUT_GPIO,
                                                  switch_input_isr, nullptr);
    if (handler_err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add switch ISR handler: %d", handler_err);
    }

    ESP_LOGI(TAG, "Switch input initialized on GPIO%d (momentary, idle level %d)",
             SWITCH_INPUT_GPIO, last_stable_level);
    return ESP_OK;
}
