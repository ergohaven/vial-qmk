// SPDX-License-Identifier: GPL-2.0-or-later
#include "fixture.hpp"

TEST_F(AutoMouseLayerKey, ManualSameLayerMoSurvivesOtherMo) {
  TestDriver driver;
  auto manual = KeymapKey(4, 1, 0, MO(4));
  auto other = KeymapKey(4, 0, 0, MO(2));
  set_keymap({manual, other, KeymapKey(0, 1, 0, MO(4)), KeymapKey(0, 0, 0, MO(2)), KeymapKey(2, 0, 0, KC_TRNS), KeymapKey(2, 1, 0, KC_TRNS)});
  activate();
  manual.press(); run_one_scan_loop();
  other.press(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(4)) << "manual MO(4) must own its layer";
  other.release(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(4));
  manual.release(); run_one_scan_loop();
  EXPECT_FALSE(layer_state_is(4));
}

TEST_F(AutoMouseLayerKey, ExternalOffThenManualReactivationIsNotAutoOwned) {
  TestDriver driver;
  auto other = KeymapKey(4, 0, 0, MO(2));
  set_keymap({other, KeymapKey(0, 0, 0, MO(2)), KeymapKey(2, 0, 0, KC_TRNS)});
  activate();
  layer_off(4);
  layer_on(4);
  other.press(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(4));
  other.release(); run_one_scan_loop();
}

TEST_F(AutoMouseLayerKey, ResolvedLtHoldDismissesAutoLayerAndKeepsRelease) {
  TestDriver driver;
  auto lt = KeymapKey(4, 0, 0, LT(2, KC_A));
  set_keymap({lt, KeymapKey(0, 0, 0, KC_Z), KeymapKey(2, 0, 0, KC_TRNS)});
  activate();
  lt.press(); idle_for(TAPPING_TERM + 1);
  EXPECT_TRUE(layer_state_is(2));
  EXPECT_FALSE(layer_state_is(4));
  lt.release(); run_one_scan_loop();
  EXPECT_FALSE(layer_state_is(2));
}

TEST_F(AutoMouseLayerKey, ToggleOwnedMouseLayerSurvivesOtherMo) {
  TestDriver driver;
  auto toggle = KeymapKey(4, 1, 0, TG(4));
  auto other = KeymapKey(4, 0, 0, MO(2));
  set_keymap({toggle, other, KeymapKey(0, 1, 0, TG(4)), KeymapKey(0, 0, 0, MO(2)), KeymapKey(2, 0, 0, KC_TRNS)});
  activate();
  tap_key(toggle);
  idle_for(300);
  EXPECT_TRUE(get_auto_mouse_toggle());
  EXPECT_TRUE(layer_state_is(4));
  other.press(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(4));
  other.release(); run_one_scan_loop();
  tap_key(toggle);
}

TEST_F(AutoMouseLayerKey, HeldMouseButtonIsNotFreshMotionAfterMoDismissal) {
  TestDriver driver;
  EXPECT_CALL(driver, send_mouse_mock(testing::_)).Times(testing::AnyNumber());
  auto button = KeymapKey(4, 1, 0, KC_MS_BTN1);
  auto other = KeymapKey(4, 0, 0, MO(2));
  set_keymap({button, other, KeymapKey(0, 1, 0, KC_Z), KeymapKey(0, 0, 0, MO(2)), KeymapKey(2, 0, 0, KC_TRNS), KeymapKey(2, 1, 0, KC_A)});
  activate();
  button.press(); run_one_scan_loop();
  EXPECT_EQ(pointing_device_get_report().buttons, 1);
  other.press(); run_one_scan_loop();
  EXPECT_FALSE(layer_state_is(4));
  idle_for(400);
  EXPECT_FALSE(layer_state_is(4)) << "held Mouse 1 must not resurrect dismissed auto layer";
  EXPECT_EQ(pointing_device_get_report().buttons, 1);
  other.release(); run_one_scan_loop();
  button.release(); run_one_scan_loop();
  EXPECT_EQ(pointing_device_get_report().buttons, 0) << "cached Mouse 1 release";
  EXPECT_EQ(get_auto_mouse_key_tracker(), 0);
}

class MoProbe : public AutoMouseLayerKey, public testing::WithParamInterface<std::tuple<int, bool, bool>> {};
TEST_P(MoProbe, ImmediateFirstAndSecondProbeAndMoAlone) {
  TestDriver driver;
  const int destination = std::get<0>(GetParam());
  const bool transparent = std::get<1>(GetParam());
  reset_on_key = std::get<2>(GetParam());
  const uint16_t expected = reset_on_key || destination > 4 ? KC_B : KC_C;
  auto mo = KeymapKey(0, 0, 0, MO(destination));
  auto probe = KeymapKey(0, 1, 0, KC_A);
  set_keymap({mo, probe, KeymapKey(4, 0, 0, transparent ? KC_TRNS : MO(destination)), KeymapKey(4, 1, 0, KC_C), KeymapKey(destination, 0, 0, KC_TRNS), KeymapKey(destination, 1, 0, KC_B)});
  activate();
  // No scan, clock advance or ordinary key between these physical events.
  send(mo, true);
  EXPECT_EQ(layer_state_is(4), !reset_on_key);
  for (int i = 0; i < 2; ++i) {
    EXPECT_REPORT(driver, (expected));
    EXPECT_EMPTY_REPORT(driver);
    send(probe, true); send(probe, false);
    VERIFY_AND_CLEAR(driver);
  }
  send(mo, false);
  EXPECT_EQ(layer_state_is(4), !reset_on_key);
  EXPECT_FALSE(layer_state_is(destination));
}
INSTANTIATE_TEST_CASE_P(DirectTransparentLowerUpperOption, MoProbe, testing::Combine(testing::Values(2, 5), testing::Bool(), testing::Bool()));

TEST_F(AutoMouseLayerKey, OrdinaryProbeMasksMissingMoResetOnBaseline) {
  TestDriver driver;
  auto probe = KeymapKey(0, 1, 0, KC_A);
  set_keymap({probe, KeymapKey(2, 1, 0, KC_B), KeymapKey(4, 1, 0, KC_C)});
  activate();
  layer_on(2);
  idle_for(30); // Phenom motion now zero, but auto layer still in timeout.
  EXPECT_TRUE(layer_state_is(4));
  EXPECT_REPORT(driver, (KC_B)); EXPECT_EMPTY_REPORT(driver);
  send(probe, true); send(probe, false);
  EXPECT_FALSE(layer_state_is(4));
  layer_off(2);
}

TEST_F(AutoMouseLayerKey, FreshMotionReactivatesButNoMotionDoesNot) {
  TestDriver driver;
  auto mo = KeymapKey(0, 0, 0, MO(2));
  set_keymap({mo, KeymapKey(4, 0, 0, KC_TRNS), KeymapKey(2, 0, 0, KC_TRNS)});
  activate(); send(mo, true); send(mo, false);
  idle_for(1000);
  EXPECT_FALSE(layer_state_is(4));
  motion = true; pointing_device_task_auto_mouse({}); motion = false;
  EXPECT_TRUE(layer_state_is(4));
}

TEST_F(AutoMouseLayerKey, ExistingTimeoutStillWorks) {
  TestDriver driver;
  activate();
  set_auto_mouse_timeout(750);
  motion = true; idle_for(300); motion = false;
  idle_for(751);
  EXPECT_FALSE(layer_state_is(4));
}

TEST_F(AutoMouseLayerKey, DisabledFeatureAndNoAutomaticOwnerDoNotRemoveManualLayers) {
  TestDriver driver;
  auto mo = KeymapKey(0, 0, 0, MO(2));
  set_keymap({mo, KeymapKey(4, 0, 0, KC_TRNS), KeymapKey(2, 0, 0, KC_TRNS)});
  layer_on(4);
  send(mo, true); send(mo, false); EXPECT_TRUE(layer_state_is(4));
  set_auto_mouse_enable(false);
  send(mo, true); send(mo, false); EXPECT_TRUE(layer_state_is(4));
}

TEST_F(AutoMouseLayerKey, LtTapUsesTapKeyNotLayerSwitch) {
  TestDriver driver;
  auto lt = KeymapKey(4, 0, 0, LT(2, KC_A));
  set_keymap({lt, KeymapKey(0, 0, 0, KC_Z)});
  activate();
  EXPECT_REPORT(driver, (KC_A)); EXPECT_EMPTY_REPORT(driver);
  send(lt, true); send(lt, false);
  EXPECT_FALSE(layer_state_is(2));
}

TEST_F(AutoMouseLayerKey, ModifierAndMouseButtonAloneKeepAutoLayerAndRelease) {
  TestDriver driver;
  EXPECT_CALL(driver, send_keyboard_mock(testing::_)).Times(testing::AnyNumber());
  EXPECT_CALL(driver, send_mouse_mock(testing::_)).Times(testing::AnyNumber());
  auto mod = KeymapKey(4, 0, 0, KC_LCTL);
  auto mouse = KeymapKey(4, 1, 0, KC_MS_BTN1);
  set_keymap({mod, mouse, KeymapKey(0, 0, 0, KC_Z), KeymapKey(0, 1, 0, KC_X)});
  activate(); send(mod, true); send(mouse, true);
  EXPECT_TRUE(layer_state_is(4)); EXPECT_EQ(get_mods(), MOD_BIT(KC_LCTL));
  EXPECT_EQ(pointing_device_get_report().buttons, 1);
  send(mouse, false); send(mod, false);
  EXPECT_TRUE(layer_state_is(4)); EXPECT_EQ(get_mods(), 0);
  EXPECT_EQ(pointing_device_get_report().buttons, 0);
}

TEST_F(AutoMouseLayerKey, RemainingLegitimateLayerSurvivesMoRelease) {
  TestDriver driver;
  auto mo = KeymapKey(0, 0, 0, MO(2));
  set_keymap({mo, KeymapKey(1, 0, 0, KC_TRNS), KeymapKey(2, 0, 0, KC_TRNS), KeymapKey(4, 0, 0, KC_TRNS)});
  layer_on(1); activate(); send(mo, true); send(mo, false);
  EXPECT_EQ(layer_state, (layer_state_t)1 << 1);
}

TEST_F(AutoMouseLayerKey, MoAloneDismissesAutoLayerAndKeepsCachedAction) {
  TestDriver driver;
  auto mo = KeymapKey(4, 0, 0, MO(2));
  set_keymap({mo, KeymapKey(0, 0, 0, MO(5)), KeymapKey(2, 0, 0, KC_TRNS)});
  activate();
  mo.press(); run_one_scan_loop();
  EXPECT_TRUE(layer_state_is(2));
  EXPECT_FALSE(layer_state_is(5));
  EXPECT_FALSE(layer_state_is(4)) << "MO alone retains automatic layer 4";
  mo.release(); run_one_scan_loop();
  EXPECT_FALSE(layer_state_is(2)) << "MO release must use cached mouse-layer binding";
  EXPECT_FALSE(layer_state_is(4));
}
