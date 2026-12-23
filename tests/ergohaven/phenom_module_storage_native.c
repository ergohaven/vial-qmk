#include "phenom_module_storage.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t flash[PHENOM_MODULE_STORE_SIZE + 64];
static int budget = -1;
static unsigned writes;
static int reads, fail_read_at = -1;
static bool step(void) { if (budget == 0) return false; if (budget > 0) --budget; return true; }
static bool read_flash(void *ctx, uint32_t off, void *out, size_t n) {
    (void)ctx;
    if (off > PHENOM_MODULE_STORE_SIZE || n > PHENOM_MODULE_STORE_SIZE - off) return false;
    if (++reads == fail_read_at) return false;
    memcpy(out, flash + 32 + off, n); return true;
}
static bool erase_flash(void *ctx, uint32_t off) {
    (void)ctx;
    if (off % 4096 || off > PHENOM_MODULE_STORE_SIZE - 4096) return false;
    ++writes;
    for (unsigned i=0;i<4096;i++) { if (!step()) return false; flash[32+off+i]=255; }
    return true;
}
static bool program_flash(void *ctx, uint32_t off, const uint8_t *data) {
    (void)ctx;
    if (off % 256 || off > PHENOM_MODULE_STORE_SIZE - 256) return false;
    ++writes;
    for (unsigned i=0;i<256;i++) {
        if (!step() || (flash[32+off+i] & data[i]) != data[i]) return false;
        flash[32+off+i] &= data[i];
    }
    return true;
}
static phenom_module_store_t store = {NULL, read_flash, erase_flash, program_flash};
static void reset(void) {
    memset(flash, 255, sizeof(flash)); memset(flash, 0xA5, 32);
    memset(flash+32+PHENOM_MODULE_STORE_SIZE, 0x5A, 32); budget=-1; writes=0;
}
static void guards(void) {
    for(unsigned i=0;i<32;i++) {
        assert(flash[i]==0xA5); assert(flash[32+PHENOM_MODULE_STORE_SIZE+i]==0x5A);
    }
}
int main(void) {
    uint8_t got[8], old[8]={0,0,50,50,10,10,0,0}, next[8]={4,2,75,25,0,60,1,3};
    reset();
    assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_EMPTY);
    assert(memcmp(got,old,8)==0 && writes==0);
    assert(phenom_module_store_save(&store,old));
    assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID && !memcmp(got,old,8));
    unsigned before=writes;
    assert(phenom_module_store_save(&store,old) && writes==before);
    for(unsigned field=0;field<8;field++) {
        uint8_t bad[8]; memcpy(bad,old,8); bad[field]=255;
        assert(!phenom_module_store_save(&store,bad) && writes==before);
    }
    /* A target-slot read error after the successful inventory scan is not an
     * occupied page and must never trigger erase/program/publication. */
    reads=0; fail_read_at=33; before=writes;
    assert(!phenom_module_store_save(&store,next));
    assert(writes==before); fail_read_at=-1;
    uint8_t snapshot[sizeof(flash)]; memcpy(snapshot,flash,sizeof(flash));
    for(int cut=0;cut<=512;cut++) {
        memcpy(flash,snapshot,sizeof(flash)); budget=cut;
        (void)phenom_module_store_save(&store,next); budget=-1;
        assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID);
        assert(!memcmp(got,old,8) || !memcmp(got,next,8)); guards();
    }
    reset();
    for(unsigned i=0;i<8;i++) { old[2]=(uint8_t)(30+i); assert(phenom_module_store_save(&store,old)); }
    memcpy(snapshot,flash,sizeof(flash));
    for(int cut=0;cut<=4608;cut++) {
        memcpy(flash,snapshot,sizeof(flash)); budget=cut;
        (void)phenom_module_store_save(&store,next); budget=-1;
        assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID);
        assert(!memcmp(got,old,8) || !memcmp(got,next,8)); guards();
    }
    reset(); budget=10; assert(!phenom_module_store_save(&store,next)); budget=-1;
    assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_ERROR); guards();
    /* A complete first body with a torn commit has no durable settings yet.
     * Retry in a fresh slot, keeping that body and commit byte-for-byte. */
    for (int first_cut = 256; first_cut < 268; ++first_cut) {
        reset(); budget=first_cut; assert(!phenom_module_store_save(&store,next)); budget=-1;
        uint8_t interrupted[512]; memcpy(interrupted,flash+32,sizeof(interrupted));
        assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_EMPTY &&
               "uncommitted first write with a verified body must allow recovery");
        before=writes;
        assert(phenom_module_store_save(&store,next) && writes==before+2);
        assert(!memcmp(interrupted,flash+32,sizeof(interrupted)));
        assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID && !memcmp(got,next,8)); guards();
    }
    reset(); budget=258; assert(!phenom_module_store_save(&store,next)); budget=-1;
    flash[32+4096]=0xA7; before=writes;
    assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_ERROR);
    assert(!phenom_module_store_save(&store,next) && writes==before); guards();
    reset();
    for(unsigned i=0;i<40;i++) { next[2]=(uint8_t)(i%101); assert(phenom_module_store_save(&store,next)); }
    assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID && !memcmp(got,next,8)); guards();
    uint8_t expected[PHENOM_DISPLAY_SETTINGS_BYTES], display[PHENOM_DISPLAY_SETTINGS_BYTES], loaded[PHENOM_DISPLAY_SETTINGS_BYTES];
    phenom_display_store_defaults(expected);
    reset();
    for (unsigned i=0;i<8;i++) { old[2]=(uint8_t)(30+i); assert(phenom_module_store_save(&store,old)); }
    assert(phenom_display_store_load(&store,loaded)==PHENOM_MODULE_STORE_VALID && !memcmp(loaded,expected,sizeof loaded));
    assert(flash[32+4]==1 && writes==16); /* V1 on wire, no migration during GET. */
    memcpy(display,expected,sizeof display);
    display[0]=1; display[5]=3; display[12]=0x10; display[13]=0x27; display[21]=1;
    memcpy(snapshot,flash,sizeof flash);
    for(int cut=0;cut<=4608;cut++) {
        memcpy(flash,snapshot,sizeof(flash)); budget=cut;
        (void)phenom_display_store_save(&store,display); budget=-1;
        assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID && !memcmp(got,old,8));
        assert(phenom_display_store_load(&store,loaded)==PHENOM_MODULE_STORE_VALID);
        assert(!memcmp(loaded,expected,sizeof loaded) || !memcmp(loaded,display,sizeof loaded)); guards();
    }
    assert(flash[32+4096+4]==2);
    memcpy(snapshot,flash,sizeof flash);
    for(int cut=0;cut<=512;cut++) {
        memcpy(flash,snapshot,sizeof(flash)); budget=cut;
        (void)phenom_module_store_save(&store,next); budget=-1;
        assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID);
        assert(!memcmp(got,old,8) || !memcmp(got,next,8));
        assert(phenom_display_store_load(&store,loaded)==PHENOM_MODULE_STORE_VALID && !memcmp(loaded,display,sizeof loaded)); guards();
    }
    assert(phenom_module_store_save(&store,next));
    assert(phenom_module_store_load(&store,got)==PHENOM_MODULE_STORE_VALID && !memcmp(got,next,8));
    assert(phenom_display_store_load(&store,loaded)==PHENOM_MODULE_STORE_VALID && !memcmp(loaded,display,sizeof loaded));
    before=writes;
    assert(phenom_display_store_save(&store,display) && writes==before);
    display[12]++;
    assert(!phenom_display_store_save(&store,display) && writes==before);
    puts("PASS: V1 display defaults without mutation, V1 to V2 rollover at 4609 byte cuts, cross-resource preservation and u16 range");
    puts("PASS: empty defaults, save/reload, identical no-write, invalid refusal, 513 append and 4609 rollover byte-cut positions, torn-first refusal, repeated sector rotation, unrelated-byte guards");
    return 0;
}
