// SPDX-License-Identifier: GPL-2.0-or-later
#include "phenom_module.h"
#include <string.h>
static bool synced_valid;
static uint8_t synced[8];
static uint32_t last_sync;
void phenom_module_sync_invalidate(void) {synced_valid=false;}
void phenom_module_sync_task(bool master, bool connected, uint32_t now) {
    if(!master) return;
    if(!connected) {synced_valid=false;return;}
    if(now-last_sync<100) return;
    last_sync=now;
    uint8_t current[8];
    if(!phenom_module_snapshot(current)) {synced_valid=false;return;}
    if(!synced_valid || memcmp(synced,current,8)) {
        synced_valid=phenom_module_peer_send(current);
        if(synced_valid) memcpy(synced,current,8);
    }
}
static uint8_t settings[8];
static uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES];
static bool initialized, certain, display_certain;
void phenom_module_init(void) {
    certain=phenom_module_store_load(&phenom_module_flash_store,settings)!=PHENOM_MODULE_STORE_ERROR;
    display_certain=phenom_display_store_load(&phenom_module_flash_store,display)!=PHENOM_MODULE_STORE_ERROR;
    initialized=true;
}
static void ensure_loaded(void) {if(!initialized) phenom_module_init();}
bool phenom_display_snapshot(uint8_t value[PHENOM_DISPLAY_SETTINGS_BYTES]) {
    ensure_loaded();
    if (!display_certain || !value) return false;
    memcpy(value, display, sizeof(display));
    return true;
}
bool phenom_display_accept(const uint8_t value[PHENOM_DISPLAY_SETTINGS_BYTES]) {
    ensure_loaded();
    if (!display_certain || !phenom_display_store_values_valid(value)) return false;
    if (!memcmp(display,value,sizeof(display))) return true;
    if (!phenom_display_store_save(&phenom_module_flash_store,value)) {
        phenom_module_init();
        return false;
    }
    memcpy(display, value, sizeof(display));
    return true;
}
// Matches the settings' canonical journal packing; wire IDs are Phenom-only.
static unsigned display_field(uint16_t qsid, unsigned *index) {
    if (qsid == 472) { *index = PHENOM_DISPLAY_SCHEME_INDEX; return 1; }
    if (qsid < 450 || qsid > 469) return 0;
    // Animation fields are retired from the host API; leave journal/RPC offsets intact.
    switch (qsid) {
        case 451: case 452: case 456: case 457: case 466: case 467: return 0;
    }
    if (qsid < 462) { *index=qsid-450; return 1; }
    if (qsid < 464) { *index=12+2*(qsid-462); return 2; }
    *index=16+qsid-464;
    return 1;
}
bool phenom_display_get(uint16_t qsid, void *value, size_t size) {
    ensure_loaded();
    unsigned index, width=display_field(qsid,&index);
    if (!display_certain || !value || !width || size<width) return false;
    if (qsid == 450 || qsid == 455) {
        // Expose the compact Clock/Player/Layout descriptor. Old Orbit falls back to Clock.
        uint8_t mode = display[index];
        *(uint8_t *)value = mode == 3 ? 2 : mode == 2 ? 0 : mode;
    } else {
        memcpy(value, display + index, width);
    }
    return true;
}
bool phenom_display_set(uint16_t qsid, const void *value, size_t size) {
    unsigned index, width=display_field(qsid,&index);
    uint8_t proposed[PHENOM_DISPLAY_SETTINGS_BYTES];
    if (!value || !width || size<width || !phenom_display_snapshot(proposed)) return false;
    if (qsid == 450 || qsid == 455) {
        uint8_t mode = *(const uint8_t *)value;
        if (mode > 2) return false;
        proposed[index] = mode == 2 ? 3 : mode;
    } else {
        memcpy(proposed + index, value, width);
    }
    return phenom_display_accept(proposed);
}
bool phenom_module_snapshot(uint8_t values[8]) {
    ensure_loaded();
    if(!certain || !values) return false;
    memcpy(values,settings,8); return true;
}
bool phenom_module_get(uint8_t index, uint8_t *value) {
    ensure_loaded();
    if(index>=8 || !value || !certain) return false;
    *value=settings[index]; return true;
}
bool phenom_module_accept(const uint8_t values[8]) {
    ensure_loaded();
    if(!certain || !phenom_module_store_values_valid(values)) return false;
    if(!phenom_module_store_save(&phenom_module_flash_store,values)) {
        // A late commit may be durable: reload the verified record instead of publishing an unverified proposal.
        phenom_module_init(); return false;
    }
    memcpy(settings,values,8); return true;
}
bool phenom_module_set(uint8_t index, uint8_t value) {
    uint8_t proposed[8];
    if(index>=8 || !phenom_module_snapshot(proposed)) return false;
    proposed[index]=value;
    return phenom_module_accept(proposed);
}
uint8_t phenom_module_local_request(bool left) {
    uint8_t value;
    return phenom_module_get(left?0:1,&value)?value:PHENOM_MODULE_REQUEST_UNAVAILABLE; // Unknown owner: keep shared GPIO parked.
}
