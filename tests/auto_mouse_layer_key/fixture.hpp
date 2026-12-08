#pragma once
// SPDX-License-Identifier: GPL-2.0-or-later
#include "test_common.hpp"
#include "keyboard_report_util.hpp"
#include "mouse_report_util.hpp"
extern "C" {
#include "pointing_device_auto_mouse.h"
}
static bool reset_on_key = true;
static bool motion = false;
extern "C" bool auto_mouse_should_reset_on_key(uint16_t, keyrecord_t *) { return reset_on_key; }
extern "C" bool auto_mouse_activation(report_mouse_t) { return motion; }

class AutoMouseLayerKey : public TestFixture {
 public:
  void SetUp() override {
    reset_on_key = true;
    motion = false;
    set_auto_mouse_enable(false);
    layer_clear();
    set_auto_mouse_layer(4);
    set_auto_mouse_enable(true);
    set_auto_mouse_timeout(60000);
  }
  void send(KeymapKey key, bool pressed) {
    keyevent_t event = {};
    event.key = key.position;
    event.pressed = pressed;
    event.time = timer_read() | 1;
    event.type = KEY_EVENT;
    action_exec(event);
  }
  void activate() {
    idle_for(300);
    motion = true;
    pointing_device_task_auto_mouse({});
    ASSERT_TRUE(layer_state_is(4));
    motion = false;
  }
};

