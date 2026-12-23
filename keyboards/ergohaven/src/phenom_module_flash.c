// SPDX-License-Identifier: GPL-2.0-or-later
#include "phenom_module.h"
#include "quantum.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/regs/addressmap.h"
#include <string.h>
#define PHENOM_MODULE_FLASH_OFFSET 0x1FA000u
_Static_assert(PICO_FLASH_SIZE_BYTES==0x200000u,"Phenom journal requires verified 2MiB flash");
_Static_assert(WEAR_LEVELING_BACKING_SIZE==0x4000u,"Phenom journal requires unchanged 16KiB EEPROM backing");
_Static_assert(PHENOM_MODULE_FLASH_OFFSET==PICO_FLASH_SIZE_BYTES-WEAR_LEVELING_BACKING_SIZE-PHENOM_MODULE_STORE_SIZE,"Phenom journal offset mismatch");
_Static_assert(PHENOM_MODULE_FLASH_OFFSET%FLASH_SECTOR_SIZE==0,"Phenom journal sector alignment");
_Static_assert(PHENOM_MODULE_STORE_PAGE_SIZE==FLASH_PAGE_SIZE && PHENOM_MODULE_STORE_SECTOR_SIZE==FLASH_SECTOR_SIZE,"Phenom journal physical geometry mismatch");
extern const uint8_t __phenom_module_flash_start[], __phenom_module_flash_end[], __flash_binary_end[];
static bool range_valid(uint32_t offset,size_t size) {
    // Symbols force the extra linker fragment to be present, not an optional comment.
    return (uintptr_t)__phenom_module_flash_start==XIP_BASE+PHENOM_MODULE_FLASH_OFFSET &&
           (uintptr_t)__phenom_module_flash_end==XIP_BASE+PHENOM_MODULE_FLASH_OFFSET+PHENOM_MODULE_STORE_SIZE &&
           (uintptr_t)__flash_binary_end<=(uintptr_t)__phenom_module_flash_start &&
           offset<=PHENOM_MODULE_STORE_SIZE && size<=PHENOM_MODULE_STORE_SIZE-offset;
}
static bool read_bytes(void *context,uint32_t offset,void *out,size_t size) {
    (void)context;
    if(!out || !range_valid(offset,size)) return false;
    memcpy(out,(const void *)(uintptr_t)(XIP_BASE+PHENOM_MODULE_FLASH_OFFSET+offset),size); return true;
}
static bool erase_sector(void *context,uint32_t offset) {
    (void)context;
    if(offset%FLASH_SECTOR_SIZE || !range_valid(offset,FLASH_SECTOR_SIZE)) return false;
    uint32_t irq=save_and_disable_interrupts();
    flash_range_erase(PHENOM_MODULE_FLASH_OFFSET+offset,FLASH_SECTOR_SIZE);
    restore_interrupts(irq); return true;
}
static bool program_page(void *context,uint32_t offset,const uint8_t *bytes) {
    (void)context;
    if(!bytes || offset%FLASH_PAGE_SIZE || !range_valid(offset,FLASH_PAGE_SIZE)) return false;
    // Pico flash routines execute from RAM. Page is copied before disabling XIP.
    uint8_t page[FLASH_PAGE_SIZE]; memcpy(page,bytes,sizeof(page));
    uint32_t irq=save_and_disable_interrupts();
    flash_range_program(PHENOM_MODULE_FLASH_OFFSET+offset,page,sizeof(page));
    restore_interrupts(irq); return true;
}
const phenom_module_store_t phenom_module_flash_store={NULL,read_bytes,erase_sector,program_page};
