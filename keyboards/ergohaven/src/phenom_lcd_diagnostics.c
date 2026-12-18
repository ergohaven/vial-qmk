// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "phenom_lcd_diagnostics.h"
#include "phenom_lcd.h"
#include "phenom_module.h"
#include "transactions.h"
#include "split_util.h"
#include "synchronization_util.h"
#include "raw_hid.h"
#include <string.h>

// All publication/core/settings access is mainloop-only. The serial dispatcher
// already holds the split mutex: its callback must NEVER acquire it recursively.
static uint8_t diagnostic_prepared[32];
static uint32_t diagnostic_prepared_at, diagnostic_probe_at, diagnostic_attempts;
static bool diagnostic_ready, diagnostic_probe_seen;

static uint32_t diagnostic_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static void diagnostic_put(uint8_t *p,uint32_t value,uint8_t count) {
    for(uint8_t i=0;i<count;i++) {p[i]=(uint8_t)value;value>>=8;}
}
static uint32_t diagnostic_add_age(uint32_t age,uint32_t elapsed) {
    return UINT32_MAX-age<elapsed ? UINT32_MAX : age+elapsed;
}
#include "phenom_lcd_id_scan_transport.inc"
static bool diagnostic_request(const uint8_t *p,uint8_t length) {
    if(!p || length!=32 || p[0]!=0xED || p[1]!=0x4C || p[2]!=1 || p[3]>1 || !diagnostic_u32(p+4)) return false;
    for(uint8_t i=8;i<32;i++) if(p[i]) return false;
    return true;
}
static void diagnostic_unavailable(uint8_t *out,const uint8_t *request,bool local) {
    memset(out,0,32);
    memcpy(out,request,8);out[1]=0xD1;out[8]=1;out[9]=0xFF;
    diagnostic_put(out+22,UINT32_MAX,4);
    diagnostic_put(out+27,UINT32_MAX,4);
    out[26]=local ? 2 : 0;
}
// Called with the split mutex held. Only prepared RAM, the RAM timer and bounded
// arithmetic/memcpy; no core getter, module getter, GPIO, journal, or peer RPC.
static void diagnostic_copy_locked(const uint8_t *request,uint8_t *out,uint32_t now) {
    if(!diagnostic_ready || diagnostic_prepared[3]!=request[3]) {
        diagnostic_unavailable(out,request,false);return;
    }
    memcpy(out,diagnostic_prepared,32);
    memcpy(out+4,request+4,4);
    uint32_t age=now-diagnostic_prepared_at;
    if(age>2000) {
        diagnostic_unavailable(out,request,(diagnostic_prepared[26]&2)!=0);
        out[8]=2;return;
    }
    out[8]=0;
    diagnostic_put(out+27,age,4);
    if(out[26]&1) diagnostic_put(out+22,diagnostic_add_age(diagnostic_u32(out+22),age),4);
}
static void diagnostic_rpc(uint8_t in_len,const void *in,uint8_t out_len,void *out) {
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
    if(out_len==36 && out) {
        memset(out,0,36);
        if(!id_scan_request(in,in_len)) return;
        uint32_t age=id_scan_copy_locked(in,out,timer_read32());
        ((uint8_t *)out)[12]&=1;diagnostic_put((uint8_t *)out+32,age,4);return;
    }
#endif
    if(out_len!=32 || !out) return;
    memset(out,0,32); // fail closed even for an invalid RPC request
    if(!diagnostic_request(in,in_len)) return;
    diagnostic_copy_locked(in,out,timer_read32());
    ((uint8_t *)out)[26]&=1; // localMCU is relative to the USB requester
}
void phenom_lcd_diagnostics_init(void) {
    split_shared_memory_lock();
    diagnostic_ready=false;
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
    id_scan_ready=false;
#endif
    split_shared_memory_unlock();
    diagnostic_probe_seen=false;diagnostic_attempts=0;
    transaction_register_rpc(RPC_PHENOM_LCD_DIAGNOSTICS,diagnostic_rpc);
}
void phenom_lcd_diagnostics_task(uint32_t now) {
    phenom_lcd_probe_snapshot_t probe;
    uint8_t values[8], packet[32]={0xED,0xD1,1};
    (void)phenom_lcd_probe_snapshot(&probe); // false means copied Not probed, not unavailable
    if(!phenom_module_snapshot(values)) return;
    if(probe.valid && (!diagnostic_probe_seen || diagnostic_attempts!=probe.attempts)) {
        diagnostic_probe_at=now;diagnostic_probe_seen=true;diagnostic_attempts=probe.attempts;
    }
    uint8_t side=is_keyboard_left()?0:1;
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
    id_scan_publish(now,values,side);
#endif
    packet[3]=side;packet[9]=values[side];packet[10]=phenom_lcd_owned()?1:0;
    packet[11]=(uint8_t)probe.result;
    diagnostic_put(packet+12,probe.first_id,3);
    diagnostic_put(packet+15,probe.second_id,3);
    diagnostic_put(packet+18,probe.attempts,4);
    diagnostic_put(packet+22,probe.valid ? now-diagnostic_probe_at : UINT32_MAX,4);
    packet[26]=2 | (probe.valid?1:0);
    split_shared_memory_lock();
    memcpy(diagnostic_prepared,packet,32);
    diagnostic_prepared_at=now;diagnostic_ready=true;
    split_shared_memory_unlock();
}
static bool diagnostic_peer_valid(const uint8_t *p,const uint8_t *request) {
    if(p[0]!=0xED || p[1]!=0xD1 || p[2]!=1 || p[3]!=request[3] || memcmp(p+4,request+4,4) || p[8]>2 || (p[26]&~1) || p[31]) return false;
    if(p[8]!=0) {
        if(p[9]!=0xFF || p[26] || diagnostic_u32(p+22)!=UINT32_MAX || diagnostic_u32(p+27)!=UINT32_MAX) return false;
        for(uint8_t i=10;i<22;i++) if(p[i]) return false;
        return true;
    }
    if(p[9]>4 || p[10]>1 || p[11]>4) return false;
    if(!(p[26]&1)) {
        if(p[11] || diagnostic_u32(p+22)!=UINT32_MAX) return false;
        for(uint8_t i=12;i<22;i++) if(p[i]) return false;
    }
    return (p[8]==2)==(diagnostic_u32(p+27)>2000);
}
bool phenom_lcd_diagnostics_hid(uint8_t *data,uint8_t length) {
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
    if(id_scan_hid(data,length)) return true;
#endif
    if(!diagnostic_request(data,length)) return false;
    uint8_t packet[32];
    bool local=data[3]==(is_keyboard_left()?0:1);
    diagnostic_unavailable(packet,data,local);
    if(local) {
        split_shared_memory_lock();
        if(diagnostic_ready) diagnostic_copy_locked(data,packet,timer_read32());
        split_shared_memory_unlock();
        packet[26]|=2;
    } else if(is_keyboard_master() && is_transport_connected()) {
        // Exactly one bounded QMK RPC, outside any split lock, on explicit HID
        // mainloop read only. No automatic retry, background peer polling or probing.
        uint32_t start=timer_read32();
        if(!transaction_rpc_exec(RPC_PHENOM_LCD_DIAGNOSTICS,32,data,32,packet) || !diagnostic_peer_valid(packet,data)) {
            diagnostic_unavailable(packet,data,false);
        } else if(packet[8]==0) {
            // Remote timestamps have a different epoch. RPC returns ages in the
            // peer clock; add whole roundtrip conservatively, never subtract it.
            uint32_t elapsed=timer_read32()-start;
            uint32_t age=diagnostic_add_age(diagnostic_u32(packet+27),elapsed);
            if(age>2000) {
                diagnostic_unavailable(packet,data,false);packet[8]=2;
            } else {
                diagnostic_put(packet+27,age,4);
                if(packet[26]&1) diagnostic_put(packet+22,diagnostic_add_age(diagnostic_u32(packet+22),elapsed),4);
            }
        }
    }
    raw_hid_send(packet,32);
    return true; // caller marks VIA's request buffer with VIAL_HID_MAGIC
}
