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
    for (unsigned i=0;i<9;++i) for(unsigned lang=0;lang<2;++lang) {
        mods=weak=oneshot=0; cur_lang=lang; should_revert_ru=false;
        keyrecord_t press={.event.pressed=true},release={.event.pressed=false};
        uint16_t code=QK_USER+12+i;
        assert(!process_record_ruen(code,&press));
        assert(last_tap==added[i]);
        assert(get_cur_lang()==LANG_EN);
        assert(should_revert_ru==(lang==LANG_RU));
        unsigned before=taps;
        assert(!process_record_ruen(code,&release)); assert(taps==before);
        now+=501; housekeeping_task_ruen(); assert(get_cur_lang()==lang);
    }
    puts("PASS nine appended symbols press/release and Russian revert");
    // Tagged user scalar v1; RuEn padding and VIA/module bits are not storage.
    uee=0x55530101; kb_settings_ruen_init(); set_ruen_mac_layout(true);
    cur_lang=LANG_EN; mods=weak=oneshot=0;
    keyrecord_t press={.event.pressed=true};
    process_record_ruen(LG_GRAVE,&press); assert(last_tap==KC_NUBS);
    process_record_ruen(LG_TILD,&press); assert(last_tap==S(KC_NUBS));
    uee=0xffffffff; kb_settings_ruen_init();
    process_record_ruen(LG_GRAVE,&press); assert(last_tap==KC_GRAVE);
    puts("PASS geometry tagged init and legacy default");
    uint8_t geometry=255; uint32_t legacy_ee=ee;
    assert(setting_set(103,1,1)==0);
    assert(setting_get(103,&geometry,1)==0 && geometry==1);
    assert(ee==legacy_ee && uee==0x55530101);
    ruen_geometry=0; kb_settings_ruen_init();
    assert(setting_get(103,&geometry,1)==0 && geometry==1);
    assert(setting_set(103,2,1)==-1 && uee==0x55530101);
    assert(setting_set(103,0,0)==-1 && setting_get(103,&geometry,0)==-1);
    kb_settings_ruen_reset(); assert(get_ruen_geometry()==0);
    puts("PASS QSID geometry SET GET reboot invalid value and reset");
    kb_settings_ruen_init(); setting_set(103,1,1);
    unsigned before=sync_calls; now+=101; housekeeping_task_ruen();
    assert(sync_calls==before+1 && sync_payload==0x55530101);
    now+=101; housekeeping_task_ruen(); assert(sync_calls==before+1);
    connected=false; housekeeping_task_ruen(); connected=true;
    now+=101; housekeeping_task_ruen(); assert(sync_calls==before+2);
    assert(geometry_receiver);
    uint8_t ack=0;uint32_t payload=0x55530100;
    geometry_receiver(4,&payload,1,&ack);assert(ack==1 && get_ruen_geometry()==0 && uee==payload);
    ack=0;payload=0xffffffff;
    geometry_receiver(4,&payload,1,&ack);assert(ack==0 && get_ruen_geometry()==0);
    puts("PASS geometry RPC reconnect resend and receiver storage/readback");
    // Receiver rejects truncated and unknown-version packets without writing.
    ack=0; payload=0x55530201; uint32_t saved=uee;
    geometry_receiver(4,&payload,1,&ack);assert(!ack && uee==saved);
    payload=0x55530101;geometry_receiver(3,&payload,1,&ack);assert(!ack && uee==saved);
    geometry_receiver(4,NULL,1,&ack);assert(!ack && uee==saved);
    set_ruen_geometry(0);sync_ok=false;before=sync_calls;
    now+=101;housekeeping_task_ruen();now+=101;housekeeping_task_ruen();assert(sync_calls==before+2);
    master=false;before=sync_calls;now+=101;housekeeping_task_ruen();assert(sync_calls==before);master=true;sync_ok=true;
    mods=weak=oneshot=0;set_ruen_toggle_mode(TG_DEFAULT);should_revert_ru=false;cur_lang=LANG_EN;
    before=taps;process_record_ruen(LG_SYNC,&press);assert(cur_lang==LANG_RU && taps==before);
    process_record_ruen(LG_SET_EN,&press);assert(cur_lang==LANG_EN);
    before=taps;process_record_ruen(LG_SET_EN,&press);assert(taps==before);
    process_record_ruen(LG_SET_RU,&press);assert(cur_lang==LANG_RU);
    assert(process_record_ruen(KC_A,&press));
    set_ruen_toggle_mode(TG_M0);cur_lang=LANG_EN;before=taps;set_lang(LANG_RU);assert(macro_id==0 && taps==before);
    set_ruen_toggle_mode(TG_M1M2);cur_lang=LANG_EN;set_lang(LANG_RU);assert(macro_id==2);set_lang(LANG_EN);assert(macro_id==1);
    puts("PASS invalid RPC, retry, peripheral guard, SYNC/EN/RU and M0/M1M2 controls");
}
