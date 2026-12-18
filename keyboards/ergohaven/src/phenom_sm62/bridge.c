// SPDX-License-Identifier: GPL-2.0-or-later
#include "bridge.h"
#include "../phenom_lcd.h"
#ifdef PHENOM_LCD_SM62_MODES
#include "modes.h"
#endif
// Only source of display data is the USB-master snapshot, already freshness-checked.
static struct {uint32_t now;uint8_t layer,lang,mods,leds;bool mac,cw,valid;const char *name;} view;
static lv_disp_t *display;
static lv_obj_t *root,*status_labels[8],*product;
static lv_disp_draw_buf_t draw_buffer;
static lv_color_t pixels[PHENOM_LCD_STRIP_MAX_PIXELS];
static lv_disp_drv_t driver;
static bool flush_ok;
static phenom_clock_view_t desired_clock = {.hours = UINT8_MAX}, scene_clock;
static bool desired_clock_stars, scene_clock_stars;
static uint32_t clock_update_at;
void phenom_sm62_set_clock(phenom_clock_view_t clock) { desired_clock = clock; }
void phenom_sm62_set_clock_stars(bool enabled) { desired_clock_stars = enabled; }
#ifdef PHENOM_LCD_SM62_MODES
// Disabled until a coherent settings snapshot is supplied. This preserves
// the existing Phenom Clock/status startup and legacy native callers.
static struct {
    uint8_t mode, ship_seconds;
    bool idle_orbit, layout, cyrillic, date, language, stars, layer, left;
    uint16_t hold;
} options = {.date=true,.language=true,.layer=true,.left=true};
static uint8_t active_mode = UINT8_MAX;
static bool ready[4], layout_entry, layout_painted;
static uint8_t view_rotation[4] = {UINT8_MAX,UINT8_MAX,UINT8_MAX,UINT8_MAX};
static uint32_t activity_at, orbit_restart_at, layout_painted_at, player_tick;
static bool activity_valid, local_activity_seen, orbit_restart_valid, restart_orbit_idle;
static bool player_tick_valid;
static bool scene_date = true, scene_language = true, scene_left = true, scene_layer = true, scene_cyrillic;
static phenom_sm62_player_snapshot_t desired_media, scene_media;
static bool media_changed;
static lv_obj_t *shown, *views[4];
static const eh_screen_t *const screens[] = {&eh_screen_clock,&eh_screen_player,&eh_screen_orbit,&eh_screen_keymap};

void phenom_lcd_set_display_settings(const uint8_t settings[22], bool left) {
    if (!settings) return;
    const uint8_t side = left ? 0 : 1;
    const uint8_t *s = settings + side * 5U;
    if (s[0] > PHENOM_LAYOUT) return;
    if ((!options.idle_orbit && s[1]) || options.ship_seconds != s[2])
        restart_orbit_idle = true;
    options.mode = s[0]; options.idle_orbit = s[1]; options.ship_seconds = s[2];
    if ((!s[3] && s[0] != PHENOM_LAYOUT) || left != options.left) layout_entry = false;
    options.layout = s[3]; options.cyrillic = s[4]; options.left = left;
    options.date = settings[10+side];
    options.hold = settings[12+2*side] | (uint16_t)settings[13+2*side] << 8;
    options.language = settings[16+side]; options.stars = settings[18+side];
    desired_clock_stars = options.stars;
}

static bool copy_media_text(char *dst, size_t capacity, const char *src) {
    if (!src) src = "";
    size_t n = 0;
    while (n+1 < capacity && src[n]) ++n;
    if (dst[n] == '\0' && !memcmp(dst,src,n)) return false;
    memcpy(dst,src,n); dst[n] = '\0';
    return true;
}

void phenom_lcd_set_media(bool active, const char *title, const char *artist,
                          uint32_t position, uint32_t duration, uint32_t now) {
    if (!active) { title = artist = NULL; duration = 0; }
    media_changed |= active != desired_media.active;
    desired_media.active = active;
    media_changed |= copy_media_text(desired_media.media_title,sizeof(desired_media.media_title),title);
    media_changed |= copy_media_text(desired_media.media_artist,sizeof(desired_media.media_artist),artist);
    position = position < duration ? position : duration;
    media_changed |= position != desired_media.media_position_seconds || duration != desired_media.media_duration_seconds;
    desired_media.media_position_seconds = position;
    desired_media.media_duration_seconds = duration;
    desired_media.media_progress_valid = duration != 0;
    desired_media.media_progress_time = now;
}

phenom_sm62_player_snapshot_t *phenom_sm62_player_snapshot(void) { return &scene_media; }
bool phenom_sm62_is_left(void) { return scene_left; }
bool phenom_sm62_cyrillic(void) { return scene_cyrillic; }
uint8_t phenom_sm62_configured_mode(void) { return options.mode; }
uint16_t phenom_sm62_hold_ms(void) { return options.hold; }
void phenom_sm62_header_visibility(lv_obj_t *number, lv_obj_t *rule, lv_obj_t *name) {
    lv_obj_t *objects[] = {number, rule, name};
    for (unsigned i = 0; i < ARRAY_SIZE(objects); ++i) {
        if (scene_layer && lv_obj_has_flag(objects[i], LV_OBJ_FLAG_HIDDEN))
            lv_obj_clear_flag(objects[i], LV_OBJ_FLAG_HIDDEN);
        else if (!scene_layer && !lv_obj_has_flag(objects[i], LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(objects[i], LV_OBJ_FLAG_HIDDEN);
    }
}

void phenom_sm62_poll(uint32_t now) {
    if (!activity_valid) { activity_at = now; activity_valid = true; }
    if (restart_orbit_idle) {
        orbit_restart_at = now;
        orbit_restart_valid = true;
        restart_orbit_idle = false;
    }
    if (phenom_sm62_layout_observe(options.left, now)) {
        activity_at = now;
        local_activity_seen = true;
        layout_entry = options.layout || options.mode == PHENOM_LAYOUT;
    }
}

static uint8_t requested_mode(uint32_t now) {
    uint32_t idle = now - activity_at;
    bool showing_layout = active_mode == PHENOM_LAYOUT;
    if ((options.layout || options.mode == PHENOM_LAYOUT) &&
        (layout_entry || (showing_layout && (!layout_painted || now-layout_painted_at < 32U)) ||
         (local_activity_seen && idle < options.hold) || phenom_sm62_layout_active(now))) return PHENOM_LAYOUT;
    // SM62 idle edits restart Orbit's timer without discarding local Layout activity.
    uint32_t orbit_idle = now - orbit_restart_at;
    if (!orbit_restart_valid || idle < orbit_idle) orbit_idle = idle;
    if (options.mode == PHENOM_ORBIT || (options.idle_orbit && orbit_idle >= (uint32_t)options.ship_seconds * 1000U))
        return PHENOM_ORBIT;
    return options.mode;
}

static bool layout_interrupt_requested(void) {
    return active_mode == PHENOM_ORBIT && layout_entry &&
           (options.layout || options.mode == PHENOM_LAYOUT);
}

bool phenom_sm62_modes_due(uint32_t now) {
    if (requested_mode(now) != active_mode || scene_date != options.date || scene_language != options.language ||
        scene_layer != options.layer || scene_left != options.left || scene_cyrillic != options.cyrillic) return true;
    switch (active_mode) {
        case PHENOM_ORBIT: return phenom_sm62_orbit_due(now);
        case PHENOM_LAYOUT: return phenom_sm62_layout_due(now);
        case PHENOM_PLAYER:
            return media_changed || phenom_sm62_player_due(now) ||
                   (phenom_sm62_player_marquee() && (!player_tick_valid || now-player_tick >= LV_DISP_DEF_REFR_PERIOD)) ||
                   phenom_sm62_clock_due(now);
        default: return phenom_sm62_clock_due(now);
    }
}

void phenom_sm62_pause_animations(void) { player_tick_valid = false; }
#endif
bool phenom_sm62_clock_due(uint32_t now) {
    return desired_clock_stars != scene_clock_stars || (scene_clock_stars && now - clock_update_at >= 50U);
}
// LVGL stays on the keyboard mainloop. Capture its real invalidations, then
// composite/transfer bounded strips, with keyboard service between transfers.
// Scene objects are immutable until that frame completes; caller arguments are
// sampled again afterwards, so a release during a frame replaces pending state.
#ifdef PHENOM_LCD_QP_REFRESH
// Freeze the LVGL damage list, using its overlap/area rule. Split each
// resulting rectangle to fit the same draw-buffer size as SM62 1.0.
static lv_area_t bands[LV_INV_BUF_SIZE];
static uint16_t band_count, band_index;
static void capture_damage(void) {
    band_count = 0;
    band_index = 0;
    for (unsigned i = 0; i < display->inv_p; ++i) bands[band_count++] = display->inv_areas[i];
    bool joined[LV_INV_BUF_SIZE] = {0};
    for (unsigned i = 0; i < band_count; ++i) {
        if (joined[i]) continue;
        for (unsigned j = 0; j < band_count; ++j) {
            if (i == j || joined[j] || !_lv_area_is_on(&bands[i], &bands[j])) continue;
            lv_area_t union_area;
            _lv_area_join(&union_area, &bands[i], &bands[j]);
            if (lv_area_get_size(&union_area) < lv_area_get_size(&bands[i]) + lv_area_get_size(&bands[j])) {
                bands[i] = union_area;
                joined[j] = true;
            }
        }
    }
    unsigned kept = 0;
    for (unsigned i = 0; i < band_count; ++i) if (!joined[i]) bands[kept++] = bands[i];
    band_count = kept;
    _lv_inv_area(display, NULL);
}
#else
static int16_t dirty_left[280], dirty_right[280];
static void damage_span(int y, int left, int right) {
    if (y < 0 || y >= driver.ver_res || right < 0 || left >= driver.hor_res || left > right) return;
    if (left < 0) left = 0;
    if (right >= driver.hor_res) right = driver.hor_res - 1;
    if (left < dirty_left[y]) dirty_left[y] = left;
    if (right > dirty_right[y]) dirty_right[y] = right;
}
#ifdef PHENOM_LCD_SM62_MODES
void phenom_sm62_damage_span(int y, int left, int right) { damage_span(y, left, right); }
#endif
static uint16_t next_row;
#endif
static bool pending, force_full = true;
static uint8_t scene_rotation = 255;
static char scene_name[25];
void phenom_sm62_reset(void) {
    pending = false; force_full = true;
#ifdef PHENOM_LCD_SM62_MODES
    // Cancel producer leases before a full GRAM repaint. Keep the saved mode.
    phenom_sm62_pause_animations();
    if (active_mode == PHENOM_ORBIT) sm62_orbit_frame_completed();
    if (active_mode == PHENOM_PLAYER) sm62_player_frame_completed();
    if (active_mode == PHENOM_CLOCK) sm62_main_frame_completed();
#endif
}
static bool scene_changed(uint8_t layer,const char *name,uint8_t lang,bool mac,uint8_t mods,uint8_t leds,bool caps_word,bool valid) {
 return memcmp(&scene_clock, &desired_clock, sizeof(scene_clock)) || view.layer!=layer || strcmp(scene_name,name) || view.lang!=lang || view.mac!=mac || view.mods!=mods || view.leds!=leds || view.cw!=caps_word || view.valid!=valid;
}
// True also when a newer caller snapshot must be applied after the current frame.
static bool more_work;
bool phenom_sm62_busy(void) { return more_work; }
LV_FONT_DECLARE(sm62_font_zen_regular_20);
LV_FONT_DECLARE(sm62_font_unbounded_16);
LV_FONT_DECLARE(sm62_font_zen_medium_16);
uint32_t timer_read32(void){return view.now;}
uint32_t timer_elapsed32(uint32_t start){return view.now-start;}
uint8_t get_current_layer(void){return view.layer;}
uint8_t get_cur_lang(void){return view.lang;}
const char *sm62_effective_layer_name(uint8_t layer){(void)layer;return view.name;}
bool sm62_local_language_enabled(void){
#ifdef PHENOM_LCD_SM62_MODES
    return scene_language;
#else
    return true;
#endif
}
bool is_hid_layout_valid(void){return view.valid && view.lang <= LANG_RU;}
bool phenom_sm62_valid(void){return view.valid;}
void sm62_stars_update(sm62_starfield_t *field) {
    const bool hidden = lv_obj_has_flag(field->object, LV_OBJ_FLAG_HIDDEN);
    if (!scene_clock_stars) {
        if (!hidden) lv_obj_add_flag(field->object, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (hidden) {
        lv_obj_clear_flag(field->object, LV_OBJ_FLAG_HIDDEN);
        field->timer = timer_read32();
        sm62_starfield_wait_for_frame(field);
    }
    sm62_starfield_update(field);
    clock_update_at = field->timer;
}
void sm62_diag_star(void){}
bool phenom_sm62_clock(uint8_t *hours, uint8_t *minutes) {
    *hours = scene_clock.hours;
    *minutes = scene_clock.minutes;
    return view.valid && *hours < 24 && *minutes < 60;
}
void phenom_sm62_clock_visibility(lv_obj_t *hours, lv_obj_t *colon, lv_obj_t *minutes, bool visible) {
    lv_obj_t *labels[] = {hours, colon, minutes, product};
    for (unsigned i = 0; i < sizeof(labels)/sizeof(*labels); ++i) {
        if (visible == (i < 3)) lv_obj_clear_flag(labels[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(labels[i], LV_OBJ_FLAG_HIDDEN);
    }
}
void sm62_date_update(lv_obj_t *label,bool force) {
    (void)force;
    if (!view.valid || !scene_clock.day
#ifdef PHENOM_LCD_SM62_MODES
        || !scene_date
#endif
    ) {
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    // Field widths are minima; reserve space even for the full input types.
    char text[sizeof("255.255.65535")];
    unsigned year = scene_clock.year_lo | ((unsigned)scene_clock.year_hi << 8);
    lv_snprintf(text, sizeof(text), "%02u.%02u.%04u", (unsigned)scene_clock.day, (unsigned)scene_clock.month, year);
    if (strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
    if (lv_obj_has_flag(label, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(label, LV_OBJ_FLAG_HIDDEN);
}
lv_obj_t *display_view_create(void){
#ifdef PHENOM_LCD_SM62_MODES
    lv_obj_t *screen = lv_obj_create(root);
    lv_obj_remove_style_all(screen);
    lv_obj_clear_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(screen,240,280);
    lv_obj_add_flag(screen,LV_OBJ_FLAG_HIDDEN);
    views[active_mode] = screen;
    return screen;
#else
    return root;
#endif
}
void display_show_view(lv_obj_t *screen){
#ifdef PHENOM_LCD_SM62_MODES
    if (shown != screen) {
        if (shown) lv_obj_add_flag(shown,LV_OBJ_FLAG_HIDDEN);
        shown = screen;
        lv_obj_clear_flag(shown,LV_OBJ_FLAG_HIDDEN);
    }
#else
    (void)screen;
#endif
}
void phenom_sm62_status_init(lv_obj_t *parent){
 product=lv_label_create(parent);
 lv_obj_set_pos(product,20,124);lv_obj_set_size(product,200,44);
 lv_obj_set_style_text_font(product,&sm62_font_zen_regular_20,0);
 lv_obj_set_style_text_color(product,lv_color_hex(0xFFF8E7),0);
 lv_obj_set_style_text_align(product,LV_TEXT_ALIGN_CENTER,0);
 lv_label_set_text_static(product,"PHENOM");
 for(uint8_t i=0;i<8;i++){
  status_labels[i]=lv_label_create(parent);
  lv_obj_set_pos(status_labels[i],16+(i%4)*55,199+(i/4)*24);
  lv_obj_set_size(status_labels[i],54,22);
  lv_obj_set_style_text_font(status_labels[i],&sm62_font_zen_medium_16,0);
  lv_obj_set_style_text_align(status_labels[i],LV_TEXT_ALIGN_CENTER,0);
 }
}
void phenom_sm62_status_update(void){
 static const uint8_t masks[]={0x11,0x44,0x22,0x88};
 const char *labels[]={"CTL",view.mac?"OPT":"ALT","SFT",view.mac?"CMD":"GUI","NUM","CAPS","SCRL",view.mac?"MAC":"WIN"};
 for(uint8_t i=0;i<8;i++){
  bool active=i<4?(view.mods&masks[i]):i==4?(view.leds&1):i==5?((view.leds&2)||view.cw):i==6?(view.leds&4):true;
  const char *text=view.valid?labels[i]:"--";
  lv_color_t color=lv_color_hex(view.valid && active?0xF2DB95:0x837F76);
  if(strcmp(lv_label_get_text(status_labels[i]),text)) lv_label_set_text_static(status_labels[i],text);
  if(lv_color_to32(lv_obj_get_style_text_color(status_labels[i],0))!=lv_color_to32(color)) lv_obj_set_style_text_color(status_labels[i],color,0);
 }
}
#ifdef PHENOM_LCD_QP_REFRESH
void qp_lvgl_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *colors);
void phenom_sm62_qp_send(const lv_area_t *area, const lv_color_t *colors) {
    if (flush_ok) flush_ok = phenom_lcd_render_flush(area->x1, area->y1, lv_area_get_width(area),
                                                      lv_area_get_height(area), (const uint8_t *)colors);
}
#else
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
void qp_lvgl_flush_input_service(void);
uint32_t phenom_lcd_refresh_clock_us(void);
#endif
static void flush(lv_disp_drv_t *drv,const lv_area_t *area,lv_color_t *colors){
 if(flush_ok) flush_ok=phenom_lcd_render_flush(area->x1,area->y1,area->x2-area->x1+1,
                                              area->y2-area->y1+1,(const uint8_t *)colors);
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
 // The Phenom transport has already stopped SPI and released CS/mutex.
 qp_lvgl_flush_input_service();
 // The pointing task can detect detach while servicing input.
 flush_ok = flush_ok && phenom_lcd_owned();
#endif
 lv_disp_flush_ready(drv);
}
#endif
bool phenom_sm62_render(uint32_t now,uint8_t rotation,uint8_t layer,const char *name,uint8_t lang,bool mac,uint8_t mods,uint8_t leds,bool caps_word,bool valid){
 rotation &= 3;
 // Rotation/GRAM reset cancels the old geometry, never mixes orientations.
 if(scene_rotation!=rotation) phenom_sm62_reset();
#ifdef PHENOM_LCD_SM62_MODES
 // Give local key feedback priority over leftover Orbit strips. SPI is
 // already idle here, and the new scene repaints the entire panel.
 if(pending && layout_interrupt_requested()) phenom_sm62_reset();
#endif
 if(!pending){
  if (!force_full &&
#ifdef PHENOM_LCD_SM62_MODES
      !phenom_sm62_modes_due(now) &&
#else
      !phenom_sm62_clock_due(now) &&
#endif
      !scene_changed(layer,name,lang,mac,mods,leds,caps_word,valid)) {more_work=false;return true;}
  view.now = now;
  scene_clock_stars = desired_clock_stars;
  scene_clock=desired_clock;
  strncpy(scene_name,name,sizeof(scene_name)-1);scene_name[sizeof(scene_name)-1]=0;
  view.layer=layer;view.name=scene_name;view.lang=lang;view.mac=mac;view.mods=mods;view.leds=leds;view.cw=caps_word;view.valid=valid;
  if(!display){
   lv_init();lv_disp_draw_buf_init(&draw_buffer,pixels,NULL,PHENOM_LCD_STRIP_MAX_PIXELS);
   lv_disp_drv_init(&driver);driver.hor_res=240;driver.ver_res=280;driver.draw_buf=&draw_buffer;
#ifdef PHENOM_LCD_QP_REFRESH
   driver.flush_cb=qp_lvgl_flush;
#else
   driver.flush_cb=flush;
#endif
   display=lv_disp_drv_register(&driver);if(!display)return false;
   root=lv_scr_act();lv_obj_remove_style_all(root);
#ifdef PHENOM_LCD_SM62_MODES
   lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
   lv_obj_set_style_bg_color(root,lv_color_hex(0x070705),0);
   lv_obj_set_style_bg_opa(root,LV_OPA_COVER,0);
#else
   eh_screen_clock.init();eh_screen_clock.load();
#endif
  }
  // Driver updates invalidate the entire display: only do this on geometry changes.
  if(scene_rotation!=rotation){
   driver.hor_res=(rotation&1)?280:240;driver.ver_res=(rotation&1)?240:280;
   lv_disp_drv_update(display,&driver);scene_rotation=rotation;
  }
#ifndef PHENOM_LCD_QP_REFRESH
  // Open the new damage list before producers contribute their own spans.
  for(unsigned y=0;y<280;y++){dirty_left[y]=280;dirty_right[y]=-1;}
#endif
#ifdef PHENOM_LCD_SM62_MODES
  uint8_t mode = requested_mode(now);
  bool changed_mode = mode != active_mode;
  active_mode = mode;
  scene_date = options.date; scene_language = options.language;
  scene_layer = options.layer; scene_left = options.left; scene_cyrillic = options.cyrillic;
  if (!ready[mode]) { screens[mode]->init(); ready[mode] = true; }
  // SM62 scenes use portrait content coordinates. Centre the viewport in
  // landscape, retaining the panel timings/rotation at the SPI boundary.
  if (view_rotation[mode] != rotation) {
      lv_obj_set_pos(views[mode], (rotation & 1) ? 20 : 0,
                     (rotation & 1) && mode != PHENOM_CLOCK ? -20 : 0);
      view_rotation[mode] = rotation;
  }
  if (mode == PHENOM_PLAYER) {
      bool title_changed = scene_media.media_title_changed || strcmp(scene_media.media_title,desired_media.media_title);
      bool artist_changed = scene_media.media_artist_changed || strcmp(scene_media.media_artist,desired_media.media_artist);
      scene_media = desired_media;
      scene_media.media_title_changed = title_changed;
      scene_media.media_artist_changed = artist_changed;
      media_changed = false;
      if (!changed_mode && player_tick_valid) {
          // Use elapsed time like SM62's QP tick, but only sample between
          // Phenom row leases and never count time spent off or on another view.
          lv_tick_inc(now-player_tick);
          lv_anim_refr_now();
      }
      player_tick = now;
      player_tick_valid = true;
  }
  if (changed_mode) {
      if (mode == PHENOM_ORBIT && options.mode != PHENOM_ORBIT) sm62_orbit_restart();
      if (mode == PHENOM_LAYOUT) layout_painted = false;
      screens[mode]->load();
      force_full = true;
  } else screens[mode]->housekeep();
  if (mode == PHENOM_LAYOUT) layout_entry = false;
#else
  eh_screen_clock.housekeep();
#endif
  if(force_full){lv_obj_invalidate(root);force_full=false;}
  lv_obj_update_layout(root);
  lv_obj_update_layout(lv_layer_top());lv_obj_update_layout(lv_layer_sys());
#ifdef PHENOM_LCD_QP_REFRESH
  capture_damage();
  pending = band_count != 0;
#else
  // LVGL 8 invalidation storage is pinned by this port. Copy dirty rectangles
  // to row spans before calling refresh: its normal loop would drain all areas.
  for(unsigned i=0;i<display->inv_p;i++){
   const lv_area_t *a=&display->inv_areas[i];
   for(int y=a->y1;y<=a->y2 && y<driver.ver_res;y++) damage_span(y,a->x1,a->x2);
  }
  _lv_inv_area(display,NULL);next_row=0;pending=true;
#endif
 }
 flush_ok=true;
#ifdef PHENOM_LCD_QP_REFRESH
 // Give USB/RAW and real split housekeeping an outer turn between bands.
 // LVGL can only issue one flush for this rectangle: it fits the draw buffer.
 if (pending) {
     lv_area_t clip = bands[band_index];
     unsigned rows = PHENOM_LCD_STRIP_MAX_PIXELS / lv_area_get_width(&clip);
     clip.y2 = LV_MIN(clip.y2, clip.y1 + (int)rows - 1);
     _lv_inv_area(display, &clip);
     lv_refr_now(display);
     flush_ok = flush_ok && phenom_lcd_owned();
     if (clip.y2 == bands[band_index].y2) ++band_index;
     else bands[band_index].y1 = clip.y2 + 1;
     pending = band_index < band_count;
 }
#else
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
 // Service input just as SM62 does, but also yield the outer USB/RAW-HID
 // loop periodically. Check between strips; a strip already started is
 // still bounded by the independent SPI deadline.
 const uint32_t started = phenom_lcd_refresh_clock_us();
 unsigned strips = 0;
#endif
 do {
  while(next_row<driver.ver_res && dirty_right[next_row]<dirty_left[next_row])next_row++;
  if(next_row==driver.ver_res) break;
  lv_area_t clip={dirty_left[next_row],next_row,dirty_right[next_row],next_row};
  // Keep the hard two-full-width-row budget per keyboard loop. In Orbit,
  // repainting a short gap is cheaper than an extra refresh/SPI window.
  int padding_limit = 16;
#ifdef PHENOM_LCD_SM62_MODES
  if(active_mode == PHENOM_ORBIT) padding_limit = 128;
#endif
  int dirty_pixels = clip.x2 - clip.x1 + 1;
  for (int following = next_row + 1;
       following < driver.ver_res && following - next_row < PHENOM_LCD_STRIP_MAX_ROWS;
       ++following) {
      if (dirty_left[following] > dirty_right[following]) {
          if (padding_limit == 16) break;
          continue;
      }
      int left = LV_MIN(clip.x1, dirty_left[following]);
      int right = LV_MAX(clip.x2, dirty_right[following]);
      int packed_pixels = (right - left + 1) * (following - next_row + 1);
      dirty_pixels += dirty_right[following] - dirty_left[following] + 1;
      if (packed_pixels > 2 * driver.hor_res || packed_pixels - dirty_pixels > padding_limit) break;
      clip.x1 = left;
      clip.x2 = right;
      clip.y2 = following;
  }
  _lv_inv_area(display,&clip);
  lv_refr_now(display);
  next_row=clip.y2+1;
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
#    ifdef PHENOM_LCD_SM62_MODES
  if(flush_ok && active_mode == PHENOM_ORBIT && (options.layout || options.mode == PHENOM_LAYOUT)) {
      // The SM62 post-flush hook has just serviced the local matrix. Latch
      // the edge now but switch scenes outside LVGL, on the next outer turn.
      phenom_sm62_poll(now + (phenom_lcd_refresh_clock_us()-started)/1000u);
      if(layout_interrupt_requested()) break;
  }
#    endif
 } while(flush_ok && ++strips < 8 && phenom_lcd_refresh_clock_us()-started < 4000u);
#else
 } while(false); // Single-strip baseline for the legacy native oracles.
#endif
 while(next_row<driver.ver_res && dirty_right[next_row]<dirty_left[next_row])next_row++;
 pending=next_row<driver.ver_res;
#endif
 if (!pending && flush_ok) {
#ifdef PHENOM_LCD_SM62_MODES
  switch (active_mode) {
    case PHENOM_ORBIT: sm62_orbit_frame_completed(); break;
    case PHENOM_PLAYER: sm62_player_frame_completed(); break;
    case PHENOM_LAYOUT:
      if (!layout_painted) { layout_painted = true; layout_painted_at = now; }
      break;
    default: sm62_main_frame_completed(); break;
  }
#else
  sm62_main_frame_completed();
#endif
 }
 more_work=pending || scene_changed(layer,name,lang,mac,mods,leds,caps_word,valid);
 return flush_ok;
}
