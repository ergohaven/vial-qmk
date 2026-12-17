static void reset_case(unsigned lang) {
    kb_settings_ruen_reset(); set_ruen_mac_layout(false);
    mods=weak=oneshot=0; cur_lang=lang; should_revert_ru=false;
    should_revert_macro=false; english_word=false; hid.layout_changed=false;
    now+=1000;
}
static void key(uint16_t code) {
    keyrecord_t press={.event.pressed=true};
    pre_process_record_ruen(code,&press); assert(!process_record_ruen(code,&press));
}
int main(int argc,char **argv) {
    const char *test=argc>1?argv[1]:"stale";
    if (!strcmp(test,"stale")) {
        reset_case(LANG_RU); key(LG_AT);
        assert(cur_lang==LANG_EN && should_revert_ru);
        hid.layout=LANG_EN;hid.layout_changed=true;
        now+=501;housekeeping_task_ruen();assert(cur_lang==LANG_RU);
        housekeeping_task_ruen();assert(cur_lang==LANG_RU && !hid.layout_changed);
        // Fresh external changes remain authoritative after the settled boundary.
        now+=501;hid.layout=LANG_EN;hid.layout_changed=true;
        housekeeping_task_ruen();assert(cur_lang==LANG_EN && !hid.layout_changed);
    } else if (!strcmp(test,"controls")) {
        const uint16_t controls[]={LG_TOGGLE,LG_SET_EN,LG_SET_RU,LG_MOD,LG_SYNC};
        for(unsigned mode=0;mode<3;++mode) for(unsigned i=0;i<5;++i) {
            reset_case(LANG_RU);set_ruen_toggle_mode(mode);key(LG_AT);
            unsigned before=taps;key(controls[i]);
            uint8_t expected=(controls[i]==LG_SET_RU || controls[i]==LG_SYNC)?LANG_RU:LANG_EN;
            assert(cur_lang==expected && !should_revert_ru);
            if(controls[i]==LG_TOGGLE || controls[i]==LG_SET_EN || controls[i]==LG_MOD || controls[i]==LG_SYNC)assert(taps==before);
            now+=501;housekeeping_task_ruen();assert(cur_lang==expected);
        }
    } else if (!strcmp(test,"macro-phase")) {
        reset_case(LANG_RU);set_ruen_toggle_mode(TG_M1M2);key(LG_AT);
        assert(cur_lang==LANG_EN && should_revert_ru && macro_id==1);
        macro_id=255;key(LG_NUM);
        assert(cur_lang==LANG_EN && should_revert_ru && macro_id==1);
        now+=501;housekeeping_task_ruen();assert(cur_lang==LANG_RU && macro_id==2);
    } else if (!strcmp(test,"sequence")) {
        const uint16_t seq[]={LG_DOT,LG_COMMA,LG_SCLN,LG_COLON,LG_QUES,LG_SLASH,LG_GRAVE,LG_TILD,LG_QUOTE,LG_DQUO,LG_LBR,LG_RBR,LG_LCBR,LG_RCBR,LG_LT,LG_GT,LG_HASH,LG_AT,LG_DLR,LG_PERC,LG_CIRC,LG_AMPR,LG_PIPE,LG_NUM};
        for(unsigned lang=0;lang<2;++lang)for(unsigned delay=0;delay<2;++delay){
            reset_case(lang);
            for(unsigned i=0;i<sizeof(seq)/sizeof(seq[0]);++i){key(seq[i]);if(delay){now+=501;housekeeping_task_ruen();}}
            now+=501;housekeeping_task_ruen();assert(cur_lang==lang && !should_revert_ru);
        }
    } else {
        fprintf(stderr, "unknown regression case: %s\n", test);
        return 2;
    }
    printf("PASS Windows synchronization %s (production owner; simulated HID/clock, not Windows timing acceptance)\n",test);
}
