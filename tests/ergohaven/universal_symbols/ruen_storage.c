int main(void) {
    const uint32_t old_user_word = 0x454e0132; // encoder settings, not ours
    uee = old_user_word;
    ee = 0xc3a50105; // initialized legacy flags, arbitrary old padding
    kb_settings_ruen_init();
    assert(get_ruen_toggle_mode() == TG_M0 && get_ruen_mac_layout());
    uint8_t geometry = 255;
    assert(setting_get(103, &geometry, 1) == 0 && geometry == 0);
    assert(ee == 0xc3a50105 && kb_writes == 0 && uee == old_user_word);
    assert(setting_set(103, 1, 1) == 0);
    assert((ee & 7) == 5 && uee == old_user_word); // legacy modes and user scalar unchanged
    uint32_t saved = ee;
    unsigned writes = kb_writes;
    assert(saved != 0xc3a50105);
    assert(setting_set(103, 1, 1) == 0 && kb_writes == writes);
    assert(setting_set(103, 2, 1) == -1 && ee == saved && uee == old_user_word);
    assert(setting_set(103, 0, 0) == -1 && setting_get(103, &geometry, 0) == -1);
    kb_settings_ruen.raw = 0;
    kb_settings_ruen_init();
    assert(setting_get(103, &geometry, 1) == 0 && geometry == 1);
    set_ruen_mac_layout(false);
    set_ruen_toggle_mode(TG_M1M2);
    kb_settings_ruen_init();
    assert(get_ruen_toggle_mode() == TG_M1M2 && !get_ruen_mac_layout());
    assert(setting_get(103, &geometry, 1) == 0 && geometry == 1);
    kb_settings_ruen_reset();
    kb_settings_ruen_init();
    assert(get_ruen_toggle_mode() == TG_DEFAULT && !get_ruen_mac_layout());
    assert(setting_get(103, &geometry, 1) == 0 && geometry == 0 && uee == old_user_word);
    puts("PASS QSID 103 legacy flags, tagged reboot, no-op/invalid writes, reset, untouched user scalar");

    uee = 0x55530101;
    ee = 0x12345005;
    kb_settings_ruen_init();
#if defined(KEYBOARD_ergohaven_phenom_rev1) || defined(KEYBOARD_ergohaven_phenom_mini_rev1) || defined(KEYBOARD_ergohaven_phenom_micro_rev1)
    assert(get_ruen_geometry() == 1 && (ee & 7) == 5 && ee != 0x12345005);
#else
    assert(get_ruen_geometry() == 0 && ee == 0x12345005);
#endif
    kb_settings_ruen_reset();
    kb_settings_ruen_init();
    assert(get_ruen_geometry() == 0 && uee == 0x55530101);
    puts("PASS Phenom-only trial migration and no re-import after reset");
}
