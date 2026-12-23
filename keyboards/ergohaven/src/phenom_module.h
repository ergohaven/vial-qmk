// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "phenom_module_storage.h"

// Journal values are historical; only 4 is used for ownership.
#define PHENOM_DISPLAY_OVERRIDE 4
#define PHENOM_MODULE_REQUEST_UNAVAILABLE UINT8_MAX

bool phenom_display_snapshot(uint8_t value[PHENOM_DISPLAY_SETTINGS_BYTES]);
bool phenom_display_accept(const uint8_t value[PHENOM_DISPLAY_SETTINGS_BYTES]);
bool phenom_display_get(uint16_t qsid, void *value, size_t size);
bool phenom_display_set(uint16_t qsid, const void *value, size_t size);
void phenom_module_init(void);
bool phenom_module_get(uint8_t index, uint8_t *value);
bool phenom_module_set(uint8_t index, uint8_t value);
bool phenom_module_accept(const uint8_t values[8]);
bool phenom_module_snapshot(uint8_t values[8]);
uint8_t phenom_module_local_request(bool left);
void phenom_module_sync_task(bool master, bool connected, uint32_t now);
bool phenom_module_peer_send(const uint8_t values[8]);
void phenom_module_sync_invalidate(void);
// Platform binding, separate from the portable journal.
extern const phenom_module_store_t phenom_module_flash_store;
