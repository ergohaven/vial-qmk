// SPDX-License-Identifier: GPL-2.0-or-later
#include "../auto_mouse_layer_key/fixture.hpp"
TEST_F(AutoMouseLayerKey, LegacyMoAloneRetainsLayerUntilOrdinaryProbe) {
  TestDriver driver;
  auto mo = KeymapKey(4, 0, 0, MO(2));
  auto probe = KeymapKey(0, 1, 0, KC_A);
  set_keymap({mo, probe, KeymapKey(0, 0, 0, MO(5)), KeymapKey(2, 0, 0, KC_TRNS), KeymapKey(2, 1, 0, KC_B), KeymapKey(4, 1, 0, KC_C)});
  activate();
  mo.press(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(4));
  mo.release(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(4));
  mo.press(); run_one_scan_loop();
  idle_for(30);
  EXPECT_REPORT(driver, (KC_B)); EXPECT_EMPTY_REPORT(driver);
  send(probe, true); send(probe, false);
  EXPECT_FALSE(layer_state_is(4));
  mo.release(); run_one_scan_loop();
}
