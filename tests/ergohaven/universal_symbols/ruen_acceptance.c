int main(void) {
    for (unsigned mac=0;mac<2;++mac) for (unsigned swap=0;swap<2;++swap) {
        kb_settings_ruen_reset(); cur_lang=LANG_EN;
        keymap_config.swap_lctl_lgui=swap;
        set_ruen_mac_layout(mac);
        mods=0x65; weak=0x12; oneshot=0xa8;
        set_lang(LANG_RU);
        printf("mac=%u swap=%u chord=0x%02x expected=0x%02x\n",mac,swap,tap_mods,mac?MOD_BIT(KC_LCTL):MOD_BIT(KC_LGUI)); fflush(stdout);
        assert(last_tap==KC_SPACE);
        assert(tap_mods==(mac?MOD_BIT(KC_LCTL):MOD_BIT(KC_LGUI)));
        assert(mods==0x65 && weak==0x12 && oneshot==0xa8);
        assert(keymap_config.swap_lctl_lgui==swap);
        assert(get_cur_lang()==LANG_RU);
    }
    puts("PASS Universal chord independent of global Ctrl/GUI swap");
    const uint16_t added[] = {KC_EXLM,KC_LPRN,KC_RPRN,KC_MINS,KC_PLUS,KC_ASTR,KC_EQL,KC_BSLS,KC_UNDS};
    const uint16_t bindings[] = {LG_EXLM,LG_LPRN,LG_RPRN,LG_MINUS,LG_PLUS,LG_ASTR,LG_EQUAL,LG_BSLS,LG_UNDS};
    const char labels[] = "!()-+*=\\_";
#if defined(KEYBOARD_ergohaven_phenom_rev1) || defined(KEYBOARD_ergohaven_phenom_mini_rev1) || defined(KEYBOARD_ergohaven_phenom_micro_rev1)
    const uint16_t base = 0x7e4c;
#else
    const uint16_t base = 0x7e43;
#endif
    char label[8];
    unsigned before;
    keyrecord_t press={.event.pressed=true};
    assert(process_record_ruen(base - 1, &press));
    assert(process_record_ruen(base + 9, &press));
    for (unsigned i=0;i<9;++i) for(unsigned lang=0;lang<2;++lang) {
        mods=weak=oneshot=0; cur_lang=lang; should_revert_ru=false;
        keyrecord_t release={.event.pressed=false};
        uint16_t code=base+i;
        assert(code==bindings[i]);
        assert(!process_record_ruen(code,&press));
        assert(last_tap==added[i]);
        assert(get_cur_lang()==LANG_EN);
        assert(should_revert_ru==(lang==LANG_RU));
        before=taps;
        assert(!process_record_ruen(code,&release)); assert(taps==before);
        now+=501; housekeeping_task_ruen(); assert(get_cur_lang()==lang);
    }
    puts("PASS nine appended symbols press/release and Russian revert");
    for (unsigned i=0;i<9;++i) {
        assert(ruen_label(label, base+i));
        assert(label[0]==labels[i] && label[1]=='\0');
    }
    kb_settings_ruen_init(); set_ruen_mac_layout(true);
    assert(setting_set(103,1,1)==0);
    cur_lang=LANG_EN; mods=weak=oneshot=0;
    process_record_ruen(LG_GRAVE,&press); assert(last_tap==KC_NUBS);
    process_record_ruen(LG_TILD,&press); assert(last_tap==S(KC_NUBS));
    set_ruen_mac_layout(false);
    process_record_ruen(LG_GRAVE,&press); assert(last_tap==KC_GRAVE); // ISO only applies with macOS
    ee=0xc3a50104; kb_settings_ruen_init(); // old EEPROM, macOS true, untagged padding
    process_record_ruen(LG_GRAVE,&press); assert(last_tap==KC_GRAVE);
    puts("PASS display legends, macOS ISO geometry and legacy ANSI default");
#ifdef SPLIT_KEYBOARD
    kb_settings_ruen_init(); setting_set(103,1,1);
    before=sync_calls; now+=101; housekeeping_task_ruen();
    assert(sync_calls==before+1 && sync_payload==0x55530101);
    now+=101; housekeeping_task_ruen(); assert(sync_calls==before+1);
    connected=false; housekeeping_task_ruen(); connected=true;
    now+=101; housekeeping_task_ruen(); assert(sync_calls==before+2);
    assert(geometry_receiver);
    uint8_t ack=0;uint32_t payload=0x55530100;
    kb_writable=false;
    geometry_receiver(4,&payload,1,&ack);assert(ack==0 && get_ruen_geometry()==1);
    kb_writable=true;
    geometry_receiver(4,&payload,1,&ack);assert(ack==1 && get_ruen_geometry()==0 && (ee&7)==4 && uee==0xffffffff);
    ack=0;payload=0xffffffff;
    geometry_receiver(4,&payload,1,&ack);assert(ack==0 && get_ruen_geometry()==0);
    puts("PASS geometry RPC reconnect resend and receiver storage/readback");
    // Receiver rejects truncated and unknown-version packets without writing.
    ack=0; payload=0x55530201; uint32_t saved=ee;
    geometry_receiver(4,&payload,1,&ack);assert(!ack && ee==saved);
    payload=0x55530101;geometry_receiver(3,&payload,1,&ack);assert(!ack && ee==saved);
    geometry_receiver(4,NULL,1,&ack);assert(!ack && ee==saved);
    set_ruen_geometry(0);sync_ok=false;before=sync_calls;
    now+=101;housekeeping_task_ruen();now+=101;housekeeping_task_ruen();assert(sync_calls==before+2);
    sync_ok=true;
    now+=101;housekeeping_task_ruen();assert(sync_calls==before+3);
    master=false;before=sync_calls;now+=101;housekeeping_task_ruen();assert(sync_calls==before);master=true;
    now+=101;housekeeping_task_ruen();assert(sync_calls==before+1 && sync_payload==0x55530100);
    puts("PASS invalid RPC, failed-write retry and sync after role change");
#endif
    mods=weak=oneshot=0;set_ruen_toggle_mode(TG_DEFAULT);should_revert_ru=false;cur_lang=LANG_EN;
    before=taps;process_record_ruen(LG_SYNC,&press);assert(cur_lang==LANG_RU && taps==before);
    process_record_ruen(LG_SET_EN,&press);assert(cur_lang==LANG_EN);
    before=taps;process_record_ruen(LG_SET_EN,&press);assert(taps==before);
    process_record_ruen(LG_SET_RU,&press);assert(cur_lang==LANG_RU);
    assert(process_record_ruen(KC_A,&press));
    set_ruen_toggle_mode(TG_M0);cur_lang=LANG_EN;before=taps;set_lang(LANG_RU);assert(macro_id==0 && taps==before);
    set_ruen_toggle_mode(TG_M1M2);cur_lang=LANG_EN;set_lang(LANG_RU);assert(macro_id==2);set_lang(LANG_EN);assert(macro_id==1);
    puts("PASS SYNC/EN/RU and M0/M1M2 controls");
}
