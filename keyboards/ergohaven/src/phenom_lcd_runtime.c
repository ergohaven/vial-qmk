// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "phenom_lcd_runtime.h"
#include "display/split_display_palette.h"
#include "phenom_sm62/clock_view.h"
#include "hid.h"
#include "phenom_module.h"
#include "phenom_lcd.h"
#include "phenom_lcd_diagnostics.h"
#include "src/eh_settings.h"
#include "src/eh_ruen.h"
#include "caps_word.h"
#include "src/eh_split_sync.h"
#include "transactions.h"
#include "split_util.h"
#include "sync_timer.h"
#include "synchronization_util.h"
#include <stddef.h>
#include <string.h>
// Internal RPC only; diagnostic wire V1/V2 remains frozen.
typedef struct {
    uint8_t layer;
    char name[LAYER_LABEL_SIZE], profile[SPLIT_DISPLAY_PROFILE_BYTES];
    uint8_t lang, mac, mods, leds, caps_word;
    phenom_clock_view_t clock;
#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
    // Optional tail: effective host-only bindings, in matrix order as LE16.
    uint8_t bindings[2 * MATRIX_ROWS * MATRIX_COLS];
#endif
} phenom_lcd_view_t;
#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
enum { PHENOM_LCD_BASE_VIEW_BYTES = offsetof(phenom_lcd_view_t, bindings) };
#else
enum { PHENOM_LCD_BASE_VIEW_BYTES = sizeof(phenom_lcd_view_t) };
#endif
_Static_assert(sizeof(phenom_lcd_view_t) <= RPC_M2S_BUFFER_SIZE, "LCD view exceeds RPC buffer");
static phenom_lcd_view_t peer_view, sent_view;
static uint8_t peer_view_bytes, sent_view_bytes;
static bool peer_view_valid, sent_view_valid;
static uint32_t last_view_sync, peer_view_received, last_view_success;

#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
static bool capture_layout_bindings(uint8_t *bindings) {
    bool any = false;
    for (uint8_t row = 0; row < MATRIX_ROWS; ++row) {
        for (uint8_t col = 0; col < MATRIX_COLS; ++col) {
            uint16_t code;
            // Same resolver as the physical key path (including transparent
            // layers and UNSET). Explicit KC_NO is still an overlay binding.
            if (hid_app_layout_get_combo_keycode(row, col, &code)) any = true;
            else code = UINT16_MAX;
            *bindings++ = code & 0xFF;
            *bindings++ = code >> 8;
        }
    }
    return any;
}
#endif
// The serial dispatcher already holds the split shared-memory mutex here.
// Only this mailbox crosses threads; settings/journal access stays on mainloop.
static uint8_t module_request[8];
static bool module_request_valid, module_pending, module_durable;
_Static_assert(PHENOM_DISPLAY_SETTINGS_BYTES <= RPC_M2S_BUFFER_SIZE, "display settings exceed RPC buffer");
static uint8_t display_request[PHENOM_DISPLAY_SETTINGS_BYTES], display_synced[PHENOM_DISPLAY_SETTINGS_BYTES];
static bool display_request_valid, display_pending, display_durable, display_synced_valid;
static uint32_t last_display_sync;

// Brightness preview is independent of every durable snapshot and mailbox.
// Two-byte {physical side, level} envelope: old peers reject this length.
enum { PREVIEW_LEASE_MS=750, PREVIEW_RELAY_INTERVAL_MS=40 };
typedef struct { uint32_t received; uint8_t value; bool active; } brightness_preview_t;
static brightness_preview_t host_preview[2], peer_preview;
static bool preview_relay_pending;
static uint32_t last_preview_relay;

static bool preview_live(const brightness_preview_t *preview, uint32_t now) {
    return preview->active && now-preview->received < PREVIEW_LEASE_MS;
}

bool phenom_lcd_brightness_preview(uint8_t side, uint8_t value) {
    if (!is_keyboard_master() || side>1 || value>PHENOM_BRIGHTNESS_PREVIEW_CANCEL) return false;
    const bool remote=side!=(is_keyboard_left()?0:1);
    if (remote && !is_transport_connected()) return false;
    // Ordinary saves on older hosts must not generate extra RPCs.
    if (remote && (value<=100 || host_preview[side].active)) preview_relay_pending=true;
    host_preview[side]=(brightness_preview_t){timer_read32(),value,value<=100};
    return true;
}

static void preview_sync_task(bool master, bool connected, uint32_t now) {
    if (!master) return;
    uint8_t remote=is_keyboard_left()?1:0;
    brightness_preview_t *preview=&host_preview[remote];
    if (!connected) {preview->active=false;preview_relay_pending=false;return;}
    if (preview->active && !preview_live(preview,now)) {
        preview->active=false;
        preview_relay_pending=false;
    }
    if (!preview_relay_pending || now-last_preview_relay<PREVIEW_RELAY_INTERVAL_MS) return;
    last_preview_relay=now;
    const uint8_t packet[]={remote, preview->value};
    if (eh_sync_settings(RPC_PHENOM_MODULE_SETTINGS,sizeof(packet),packet)) preview_relay_pending=false;
    // Don't keep retrying a lost cancellation: the receiver's lease is finite.
    if (!preview->active) preview_relay_pending=false;
}

static void module_rpc(uint8_t in_len,const void *in,uint8_t out_len,void *out) {
    if(out_len!=1 || !out) return;
    *(uint8_t *)out=0;
    // Same transaction ID, disjoint payload widths; old peers ignore new data.
    if (in_len==2) {
        const uint8_t *packet=in;
        if (!packet || is_keyboard_master() || packet[0]!=(is_keyboard_left()?0:1) ||
                packet[1]>PHENOM_BRIGHTNESS_PREVIEW_CANCEL) return;
        peer_preview=(brightness_preview_t){timer_read32(),packet[1],packet[1]<=100};
        eh_sync_settings_ack(out_len,out);
        return;
    }
    if(in_len==sizeof(display_request)) {
        if(!phenom_display_store_values_valid(in)) return;
        if(display_request_valid && display_durable && !memcmp(display_request,in,in_len)) {
            eh_sync_settings_ack(out_len,out);
            return;
        }
        memcpy(display_request,in,in_len);
        display_request_valid=true;
        display_pending=true;
        display_durable=false;
        return;
    }
    if(in_len!=8 || !in || !phenom_module_store_values_valid(in)) return;
    if(module_request_valid && !memcmp(module_request,in,8) && module_durable) {
        eh_sync_settings_ack(out_len,out);
        return;
    }
    memcpy(module_request,in,8);
    module_request_valid=true;
    module_pending=true;
    module_durable=false;
}
static void module_persist_task(void) {
    uint8_t request[8];
    split_shared_memory_lock();
    bool pending=module_pending;
    if(pending) {
        memcpy(request,module_request,8);
        module_pending=false;
        module_durable=false;
    }
    split_shared_memory_unlock();
    if(!pending) return;
    // No transport lock across even an unchanged-value journal scan or flash I/O.
    bool saved=phenom_module_accept(request);
    split_shared_memory_lock();
    if(saved && module_request_valid && !memcmp(module_request,request,8)) {
        module_durable=true;
        module_pending=false;
    }
    // Failure consumes this attempt, not a later received retry/new request.
    split_shared_memory_unlock();
}
static void display_sync_task(bool master, bool connected, uint32_t now) {
    uint8_t current[PHENOM_DISPLAY_SETTINGS_BYTES];
    if(!master) {
        split_shared_memory_lock();
        bool pending=display_pending;
        if(pending) {
            memcpy(current,display_request,sizeof(current));
            display_pending=false;
        }
        split_shared_memory_unlock();
        if(!pending || !phenom_display_accept(current)) return;
        split_shared_memory_lock();
        if(display_request_valid && !memcmp(current,display_request,sizeof(current))) {
            display_durable=true;
            display_pending=false;
        }
        split_shared_memory_unlock();
        return;
    }
    if(!connected) {display_synced_valid=false;return;}
    if(now-last_display_sync<100) return;
    last_display_sync=now;
    if(!phenom_display_snapshot(current)) {display_synced_valid=false;return;}
    if(display_synced_valid && !memcmp(display_synced,current,sizeof(current))) return;
    display_synced_valid=eh_sync_settings(RPC_PHENOM_MODULE_SETTINGS,sizeof(current),current);
    if(display_synced_valid) memcpy(display_synced,current,sizeof(current));
}
#ifdef PHENOM_LCD_SM62_MODES
typedef struct {
    char title[256], artist[32];
    uint32_t position, duration, progress_time; // Receipt time of the host progress report, in the master's clock.
} phenom_media_t;
typedef struct { uint8_t sequence, part, bytes[46]; } phenom_media_packet_t;
_Static_assert(sizeof(phenom_media_packet_t) <= RPC_M2S_BUFFER_SIZE && sizeof(phenom_media_packet_t) != PHENOM_LCD_BASE_VIEW_BYTES && sizeof(phenom_media_packet_t) != sizeof(phenom_lcd_view_t), "invalid media RPC envelope");
enum { MEDIA_PARTS = (sizeof(phenom_media_t)+45)/46 };
_Static_assert(MEDIA_PARTS == 7, "media progress time must fit in the existing final part");
enum { MEDIA_PROGRESS_TTL_MS = 10000, MEDIA_CLOCK_SKEW_MS = 1000 };
static bool media_progress_fresh(uint32_t now, uint32_t received) {
    const uint32_t elapsed = now - received;
    // Both halves use the master's time. Allow a slightly late clock update,
    // as for split input activity, without treating it as a long elapsed time.
    return elapsed < MEDIA_PROGRESS_TTL_MS || elapsed > UINT32_MAX - MEDIA_CLOCK_SKEW_MS;
}
// Writable by the split callback only while the split lock is held.
static phenom_media_t media_staging, peer_media;
static uint8_t media_rx_sequence, media_rx_parts;
static uint32_t peer_media_received;
static bool peer_media_valid;
// Mainloop-only transmit snapshot. Never revise it while parts are in flight.
static phenom_media_t media_tx;
static uint8_t media_tx_sequence, media_tx_part;
static uint32_t media_attempt, media_delivered;
static bool media_sending, media_sent;
static bool media_present(const phenom_media_t *m) { return m->title[0] || m->artist[0] || m->duration; }
static void media_receive(const phenom_media_packet_t *packet, void *out) {
    const unsigned part=packet->part;
    if(part>=MEDIA_PARTS) return;
    const unsigned off=part*sizeof(packet->bytes);
    const unsigned len=sizeof(media_staging)-off<sizeof(packet->bytes)?sizeof(media_staging)-off:sizeof(packet->bytes);
    uint8_t *dest=(uint8_t *)&media_staging+off;
    if(part==0 && (!media_rx_parts || media_rx_sequence!=packet->sequence)) {
        media_rx_sequence=packet->sequence;
        media_rx_parts=0;
    }
    if(packet->sequence!=media_rx_sequence || part>media_rx_parts) return;
    if(part<media_rx_parts) {
        if(!memcmp(dest,packet->bytes,len)) eh_sync_settings_ack(1,out);
        return;
    }
    memcpy(dest,packet->bytes,len);
    if(part+1==MEDIA_PARTS) {
        if(media_staging.title[255] || media_staging.artist[31]) return;
        peer_media=media_staging;
        peer_media_received=timer_read32();
        peer_media_valid=true;
    }
    ++media_rx_parts;
    eh_sync_settings_ack(1,out);
}
static void media_sync(const phenom_media_t *source, bool connected, uint32_t now) {
    if(!connected) {media_sending=false;media_sent=false;return;}
    if(now-media_attempt<30) return;
    if(!media_sending) {
        if(!media_sent && !media_present(source)) return;
        if(media_sent && !memcmp(&media_tx,source,sizeof(media_tx)) &&
           (!media_present(source) || now-media_delivered<750)) return;
        media_tx=*source;
        ++media_tx_sequence;
        media_tx_part=0;
        media_sending=true;
    }
    media_attempt=now;
    phenom_media_packet_t packet={.sequence=media_tx_sequence,.part=media_tx_part};
    const unsigned off=media_tx_part*sizeof(packet.bytes);
    const unsigned len=sizeof(media_tx)-off<sizeof(packet.bytes)?sizeof(media_tx)-off:sizeof(packet.bytes);
    memcpy(packet.bytes,(const uint8_t *)&media_tx+off,len);
    if(!eh_sync_settings(RPC_PHENOM_LCD_VIEW,sizeof(packet),&packet)) {
        media_sending=false; // retry with a new sequence and the latest host view
        return;
    }
    if(++media_tx_part==MEDIA_PARTS) {
        media_sending=false;media_sent=true;media_delivered=now;
    }
}
#endif
static void view_rpc(uint8_t in_len,const void *in,uint8_t out_len,void *out) {
#ifdef PHENOM_LCD_SM62_MODES
    if(in_len==sizeof(phenom_media_packet_t) && in && out_len==1 && out) {
        *(uint8_t *)out=0;
        media_receive(in,out);
        return;
    }
#endif
    if((in_len!=PHENOM_LCD_BASE_VIEW_BYTES && in_len!=sizeof(peer_view)) || !in || out_len!=1 || !out) return;
    // The serial dispatcher owns this scratch until the validated view is
    // published; the foreground loop only reads peer_view under its mutex.
    static phenom_lcd_view_t value;
    memcpy(&value,in,in_len);
    if(value.layer>=DYNAMIC_KEYMAP_LAYER_COUNT || value.name[LAYER_LABEL_SIZE-1] || value.profile[SPLIT_DISPLAY_PROFILE_BYTES-1] || (value.lang>1 && value.lang!=UINT8_MAX) || value.mac>1 || value.caps_word>1 ||
       (value.clock.hours != UINT8_MAX && (value.clock.hours > 23 || value.clock.minutes > 59)) ||
       (value.clock.day && (value.clock.day > 31 || !value.clock.month || value.clock.month > 12 ||
                            (value.clock.year_lo | (value.clock.year_hi << 8)) < 2000 ||
                            (value.clock.year_lo | (value.clock.year_hi << 8)) > 9999))) return;
    memcpy(&peer_view,&value,in_len);
    peer_view_bytes=in_len; peer_view_received=timer_read32(); peer_view_valid=true; eh_sync_settings_ack(out_len,out);
}
bool phenom_module_peer_send(const uint8_t values[8]) {
    return eh_sync_settings(RPC_PHENOM_MODULE_SETTINGS,8,values);
}
void phenom_lcd_runtime_init(void) {
    // Early encoder init may already have loaded storage. Use the same
    // snapshot and never write defaults on initialization.
    uint8_t values[8]; (void)phenom_module_snapshot(values);
    memset(host_preview,0,sizeof(host_preview));
    split_shared_memory_lock();
    peer_preview.active=false;
    split_shared_memory_unlock();
    preview_relay_pending=false;
    phenom_module_sync_invalidate(); sent_view_valid=false; display_synced_valid=false;
    transaction_register_rpc(RPC_PHENOM_MODULE_SETTINGS,module_rpc);
    transaction_register_rpc(RPC_PHENOM_LCD_VIEW,view_rpc);
    phenom_lcd_diagnostics_init();
}
void phenom_lcd_runtime_task(void) {
    module_persist_task();
    uint32_t now=timer_read32();
    phenom_lcd_diagnostics_task(now);
    bool master=is_keyboard_master(), connected=is_transport_connected();
    phenom_module_sync_task(master,connected,now);
    display_sync_task(master,connected,now);
    preview_sync_task(master,connected,now);
    static phenom_lcd_view_t view;
#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
    static bool bindings_cached, has_bindings;
    static uint32_t bindings_generation;
    const uint8_t previous_layer = view.layer;
    if (!master) bindings_cached = false;
#endif
    memset(&view,0,PHENOM_LCD_BASE_VIEW_BYTES);
    view.lang=UINT8_MAX;
    view.clock.hours=UINT8_MAX;
    uint8_t view_bytes=PHENOM_LCD_BASE_VIEW_BYTES;
#ifdef PHENOM_LCD_SM62_MODES
    // This task runs only from housekeeping. Keep the media working
    // copy off the process stack while rendering or persisting peer state.
    // RPC callbacks use separate buffers; nothing retains this scratch copy.
    static phenom_media_t media;
    memset(&media,0,sizeof(media));
#endif
    bool valid=master;
    uint8_t side=is_keyboard_left()?0:1;
    if (!preview_live(&host_preview[side],now)) host_preview[side].active=false;
    brightness_preview_t preview=host_preview[side];
    split_shared_memory_lock();
    // An RPC can publish after the task starts. Sample the clock under the
    // same lock as its receive timestamp so a fresh packet cannot look expired.
    const uint32_t peer_now=timer_read32();
    if(!connected || master || !preview_live(&peer_preview,peer_now)) peer_preview.active=false;
    if(!master) preview=peer_preview;
    if(!connected) {sent_view_valid=false;peer_view_valid=false;}
    if(!master && connected && peer_view_valid && peer_now-peer_view_received<=2000u) {
        view_bytes=peer_view_bytes;
        memcpy(&view,&peer_view,view_bytes);
        valid=true;
    }
#ifdef PHENOM_LCD_SM62_MODES
    if(!connected) {peer_media_valid=false;media_rx_parts=0;}
    if(!master && connected && peer_media_valid && peer_now-peer_media_received<=2000u) media=peer_media;
#endif
    split_shared_memory_unlock();
    if(master) {
        view.layer=get_current_layer();
#ifdef EH_APP_LAYOUT_ENABLE
        strncpy(view.profile,hid_app_layout_profile_name(),sizeof(view.profile)-1);
        if (!hid_app_layout_get_name(view.layer, view.name, sizeof(view.name)))
#endif
        {
            const char *name=layer_name(view.layer);
            if(name) strncpy(view.name,name,sizeof(view.name)-1);
        }
        const hid_data_t *host = get_hid_data();
#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
        const uint32_t generation = hid_app_layout_visual_generation();
        if (!bindings_cached || view.layer != previous_layer || bindings_generation != generation) {
            has_bindings = capture_layout_bindings(view.bindings);
            // A lease can expire during the resolver loop. Never publish or
            // cache a matrix assembled on both sides of that transition.
            bindings_cached = generation == hid_app_layout_visual_generation();
            bindings_generation = generation;
            has_bindings &= bindings_cached;
        }
        if (has_bindings) view_bytes=sizeof(view);
#endif
#ifdef PHENOM_LCD_SM62_MODES
        if(is_hid_media_active()) {
            strncpy(media.title,host->media_title,sizeof(media.title)-1);
            strncpy(media.artist,host->media_artist,sizeof(media.artist)-1);
            if(host->media_progress_valid && media_progress_fresh(timer_read32(),host->media_progress_time)) {
                media.duration=host->media_duration_seconds;
                media.position=host->media_position_seconds;
                media.progress_time=host->media_progress_time;
            }
        }
        media_sync(&media,connected,now);
#endif
        if (is_hid_layout_valid()) view.lang = get_cur_lang();
        if (is_hid_time_active()) {
            view.clock.hours = host->hours;
            view.clock.minutes = host->minutes;
            if (host->date_valid) {
                view.clock.day = host->day;
                view.clock.month = host->month;
                view.clock.year_lo = host->year;
                view.clock.year_hi = host->year >> 8;
            }
        }
        view.mac=keymap_config.swap_lctl_lgui;
        view.mods=get_mods() | get_oneshot_mods();
        view.leds=host_keyboard_led_state().raw;
        view.caps_word=is_caps_word_on();
    }
    if(master && connected && now-last_view_sync>=100) {
        last_view_sync=now;
        if(!sent_view_valid || sent_view_bytes!=view_bytes || memcmp(&view,&sent_view,view_bytes) || now-last_view_success>=500u) {
            sent_view_valid=eh_sync_settings(RPC_PHENOM_LCD_VIEW,view_bytes,&view);
            if(sent_view_valid) {memcpy(&sent_view,&view,view_bytes);sent_view_bytes=view_bytes;last_view_success=now;}
        }
    }
    if(phenom_lcd_owned()) {
        uint8_t values[8];
        // ADC0 ownership survives an unreadable journal. Use defaults for
        // this frame only; keep settings access and writes fail-closed.
        if(!phenom_module_snapshot(values)) phenom_module_store_defaults(values);
        uint8_t brightness=preview.active?preview.value:values[2+side];
#ifdef PHENOM_LCD_SM62_MODES
        uint8_t settings[PHENOM_DISPLAY_SETTINGS_BYTES];
        if(!phenom_display_snapshot(settings)) phenom_display_store_defaults(settings);
        phenom_lcd_set_display_settings(settings,side==0);
        if(settings[20+side]) brightness=0;
        // Keep text and the link heartbeat independent of the progress sample.
        // A part sent just before expiry can arrive after it on the peripheral.
        if(!master && media.duration && !media_progress_fresh(sync_timer_read32(),media.progress_time)) {
            media.position=media.duration=0;
        }
        phenom_lcd_set_media(media_present(&media),media.title,media.artist,media.position,media.duration);
#endif
        phenom_lcd_set_profile_name(view.profile);
#ifdef EH_APP_LAYOUT_MATRIX_ENABLE
        phenom_lcd_set_layout_bindings(view.layer, view_bytes == sizeof(view) ? view.bindings : NULL);
#endif
        phenom_lcd_set_clock(view.clock);
        phenom_lcd_set_status(view.lang,view.mac,view.mods,view.leds,view.caps_word,valid);
        phenom_lcd_task(now,brightness,values[4+side],values[6+side],view.layer,view.name,master,connected,now-last_input_activity_elapsed());
    }
}
