#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PHENOM_MODULE_SETTINGS_COUNT 8u
#define PHENOM_DISPLAY_SETTINGS_BYTES 23u
#define PHENOM_DISPLAY_SCHEME_INDEX 22u
#define PHENOM_MODULE_STORE_PAGE_SIZE 256u
#define PHENOM_MODULE_STORE_SECTOR_SIZE 4096u
#define PHENOM_MODULE_STORE_SIZE (2u * PHENOM_MODULE_STORE_SECTOR_SIZE)

/* Bytes: left/right request, brightness, timeout minutes, rotation.
 * 0 Auto, 1 None, 2 Trackball, 3 Touchpad, 4 Display. No legacy EEPROM offsets move.
 * Backend addresses are RELATIVE to a separately linker-reserved two-sector area.
 * Backend must return false for I/O/verification failure; never wrap offsets.
 */
typedef struct {
    void *context;
    bool (*read)(void *, uint32_t, void *, size_t);
    bool (*erase_sector)(void *, uint32_t);
    bool (*program_page)(void *, uint32_t, const uint8_t *);
} phenom_module_store_t;

typedef enum {
    PHENOM_MODULE_STORE_ERROR = -1,
    PHENOM_MODULE_STORE_EMPTY = 0,
    PHENOM_MODULE_STORE_VALID = 1,
} phenom_module_store_result_t;

void phenom_module_store_defaults(uint8_t values[PHENOM_MODULE_SETTINGS_COUNT]);
bool phenom_module_store_values_valid(const uint8_t values[PHENOM_MODULE_SETTINGS_COUNT]);
phenom_module_store_result_t phenom_module_store_load(const phenom_module_store_t *store, uint8_t values[PHENOM_MODULE_SETTINGS_COUNT]);
/* Two-phase body/readback/commit/readback. Identical verified saves do no writes.
 * Failure never authorizes publication of the proposed RAM settings. A late
 * commit may already be durable; caller must reload/mark uncertainty, not erase.
 */
bool phenom_module_store_save(const phenom_module_store_t *store, const uint8_t values[PHENOM_MODULE_SETTINGS_COUNT]);

/* Canonical bytes: QSIDs 230..241, two little-endian u16s 242/243,
 * then QSIDs 244..249. Separate from module settings and EEPROM. */
void phenom_display_store_defaults(uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES]);
bool phenom_display_store_values_valid(const uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES]);
phenom_module_store_result_t phenom_display_store_load(const phenom_module_store_t *store, uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES]);
bool phenom_display_store_save(const phenom_module_store_t *store, const uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES]);
