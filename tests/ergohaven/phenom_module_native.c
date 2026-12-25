#include "phenom_module.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t flash[8192];
static unsigned writes;
static bool fail_read, fail_program;
static bool rd(void *ctx,uint32_t off,void *out,size_t n) {(void)ctx;if(fail_read || off>8192 || n>8192-off)return false;memcpy(out,flash+off,n);return true;}
static bool erase(void *ctx,uint32_t off) {(void)ctx;assert(off<=4096 && off%4096==0);writes++;memset(flash+off,255,4096);return true;}
static bool prog(void *ctx,uint32_t off,const uint8_t *b) {(void)ctx;assert(off<=8192-256 && off%256==0);writes++;if(fail_program)return false;for(unsigned i=0;i<256;i++)flash[off+i]&=b[i];return true;}
const phenom_module_store_t phenom_module_flash_store={0,rd,erase,prog};
static unsigned attempts;
static bool ack=true;
static uint8_t peer[8];
bool phenom_module_peer_send(const uint8_t values[8]) {attempts++;memcpy(peer,values,8);return ack;}
int main(void) {
    memset(flash,255,sizeof(flash)); phenom_module_init();
    uint8_t v[8],expected[]={0,0,50,50,10,10,0,0};
    assert(phenom_module_snapshot(v) && "empty flash must expose defaults without writing");
    assert(!memcmp(v,expected,8) && !writes);
    uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES];
    const uint8_t hold[]={0xe8,0x03}, invalid[]={0x11,0x27};
    assert(phenom_display_snapshot(display) && display[0]==0 && display[5]==0 && !writes);
    /* Preserve legacy Orbit/star bytes on load; present Clock without a flash write. */
    display[5]=2; display[6]=1; display[7]=0; display[19]=1;
    assert(phenom_display_store_save(&phenom_module_flash_store,display));
    phenom_module_init();
    unsigned legacy_writes=writes;
    uint8_t projected=255;
    assert(phenom_display_get(455,&projected,1) && projected==0 && writes==legacy_writes);
    assert(!phenom_display_get(456,&projected,1) && !phenom_display_set(467,&projected,1));
    uint8_t layout=2;
    assert(phenom_display_set(450,&layout,1));
    assert(phenom_display_snapshot(display) && display[0]==3);
    assert(phenom_display_get(450,&projected,1) && projected==2);
    layout=3;
    assert(!phenom_display_set(450,&layout,1));
    assert(phenom_display_set(462,hold,2));
    assert(!phenom_display_set(462,hold,1) && !phenom_display_set(463,invalid,2));
    phenom_module_init();
    assert(phenom_display_snapshot(display) && !memcmp(display+12,hold,2) && display[14]==244);
    uint8_t mode=1;
    assert(phenom_display_set(455,&mode,1));
    assert(phenom_display_snapshot(display) && display[5]==1 && display[0]==3);
    assert(phenom_module_set(0,4)); assert(phenom_module_local_request(true)==4 && phenom_module_local_request(false)==0);
    unsigned count=writes; assert(count && phenom_module_set(0,4) && writes==count);
    assert(!phenom_module_set(0,5) && !phenom_module_set(2,101) && !phenom_module_set(4,61) && !phenom_module_set(6,4) && !phenom_module_set(8,0));
    assert(writes==count);
    phenom_module_init(); assert(phenom_module_get(0,v) && *v==4);
    assert(phenom_display_snapshot(display) && !memcmp(display+12,hold,2) && display[5]==1);
    fail_program=true; assert(!phenom_module_set(0,1)); fail_program=false;
    assert(phenom_module_get(0,v) && *v==4);
    assert(phenom_module_snapshot(v)); v[1]=3; assert(phenom_module_accept(v));
    assert(phenom_module_local_request(false)==3 && phenom_module_local_request(true)==4);
    fail_read=true; phenom_module_init(); assert(!phenom_module_snapshot(v));
    assert(phenom_module_local_request(true)==PHENOM_MODULE_REQUEST_UNAVAILABLE && "uncertain storage must fail closed, not reset/drive LCD");
    assert(!phenom_module_set(0,0)); fail_read=false;
    phenom_module_init(); assert(phenom_module_local_request(true)==4);
    phenom_module_sync_task(false,true,100); assert(!attempts);
    phenom_module_sync_task(true,true,100); assert(attempts==1 && peer[0]==4 && peer[1]==3);
    phenom_module_sync_task(true,true,200); assert(attempts==1);
    assert(phenom_module_set(1,4)); ack=false;
    phenom_module_sync_task(true,true,300); assert(attempts==2 && peer[1]==4);
    assert(phenom_module_set(1,3)); ack=true;
    phenom_module_sync_task(true,true,400); assert(attempts==3 && peer[1]==3);
    phenom_module_sync_task(true,false,500); memset(peer,0,8);
    phenom_module_sync_task(true,true,600); assert(attempts==4 && peer[0]==4 && peer[1]==3);
    puts("PASS: master-only ACK cache/retry, revert after late failure, disconnect/reconnect resend");
    puts("PASS: actual journal+runtime defaults/no-writes, validated side settings, verified save, failure/reload, uncertainty fail-closed");
}
