#ifdef EH_PHENOM_UNIVERSAL_SYMBOLS
#error unrelated board opted into new policy
#endif
int main(void) {
 for(unsigned mac=0;mac<2;++mac) for(unsigned swap=0;swap<2;++swap){
  kb_settings_ruen_reset();set_ruen_mac_layout(mac);keymap_config.swap_lctl_lgui=swap;
  cur_lang=LANG_EN;mods=weak=oneshot=0;set_lang(LANG_RU);
  assert(tap_mods==(swap?MOD_BIT(KC_LCTL):MOD_BIT(KC_LGUI)));
  keyrecord_t press={.event.pressed=true};assert(process_record_ruen(QK_USER+12,&press));
  uint8_t g=255;assert(setting_get(103,&g,1)==-1 && uee==0xffffffff);
 }
 puts("PASS non-Phenom legacy chord and keycode/settings boundaries");
}
