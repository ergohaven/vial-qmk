// SPDX-License-Identifier: GPL-2.0-or-later
// Included by phenom_lcd_diagnostics.c: shares the existing diagnostic RPC ID,
// lock discipline and integer helpers. No new transport owner.
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
static uint8_t id_scan_prepared[3][32];
static uint32_t id_scan_prepared_at;
static bool id_scan_ready;
static bool id_scan_request(const uint8_t *p,uint8_t length) {
    if(!p || length!=32 || p[0]!=0xed || p[1]!=0x4c || p[2]!=2 || p[3]>1 || !diagnostic_u32(p+4) || p[8]>2) return false;
    for(uint8_t i=9;i<32;i++) if(p[i]) return false;
    return true;
}
static void id_scan_metadata(uint8_t *p,uint8_t page) {
    p[9]=page;p[13]=page?8:2;p[14]=page==2?4:0;p[15]=1;
}
static void id_scan_unavailable(uint8_t *out,const uint8_t *request,bool local) {
    memset(out,0,32);memcpy(out,request,8);out[1]=0xd2;out[8]=1;
    out[10]=0xff;out[12]=local?2:0;id_scan_metadata(out,request[8]);
    diagnostic_put(out+28,UINT32_MAX,4);
}
// Caller holds split mutex. RPC returns four INTERNAL age bytes after the
// unchanged 32-byte wire page; USB never sees those bytes. This is necessary
// to detect prepared age crossing 2000ms in transit without mixing clocks.
static uint32_t id_scan_copy_locked(const uint8_t *request,uint8_t *out,uint32_t now) {
    if(!id_scan_ready || id_scan_prepared[0][3]!=request[3]) {
        id_scan_unavailable(out,request,false);return UINT32_MAX;
    }
    const uint8_t *p=id_scan_prepared[request[8]];
    uint32_t age=now-id_scan_prepared_at;
    if(age>2000) {id_scan_unavailable(out,request,(p[12]&2)!=0);out[8]=2;return UINT32_MAX;}
    memcpy(out,p,32);memcpy(out+4,request+4,4);
    if(out[12]&1) diagnostic_put(out+28,diagnostic_add_age(diagnostic_u32(out+28),age),4);
    return age;
}
static void id_scan_publish(uint32_t now,const uint8_t values[8],uint8_t side) {
    phenom_lcd_id_scan_t scan;
    (void)phenom_lcd_id_scan_snapshot(&scan); // mainloop only
    uint8_t pages[3][32];
    for(uint8_t page=0;page<3;page++) {
        uint8_t *p=pages[page];memset(p,0,32);p[0]=0xed;p[1]=0xd2;p[2]=2;p[3]=side;
        p[10]=values[side];p[11]=phenom_lcd_owned()?1:0;p[12]=2|(scan.valid?1:0);id_scan_metadata(p,page);
        if(scan.valid) {
            diagnostic_put(p+16,scan.id[page][0],3);diagnostic_put(p+19,scan.id[page][1],3);
            diagnostic_put(p+22,scan.registers[page][0],3);diagnostic_put(p+25,scan.registers[page][1],3);
        }
        diagnostic_put(p+28,scan.valid?now-scan.captured_at:UINT32_MAX,4);
    }
    split_shared_memory_lock();memcpy(id_scan_prepared,pages,sizeof(pages));id_scan_prepared_at=now;id_scan_ready=true;split_shared_memory_unlock();
}
static bool id_scan_peer_valid(const uint8_t *p,const uint8_t *request) {
    if(p[0]!=0xed || p[1]!=0xd2 || p[2]!=2 || p[3]!=request[3] || memcmp(p+4,request+4,4) || p[8]>2 || p[9]!=request[8] || (p[12]&~1) || p[13]!=(p[9]?8:2) || p[14]!=(p[9]==2?4:0) || p[15]!=1) return false;
    if(p[8]) {
        if(p[10]!=0xff || p[11] || p[12] || diagnostic_u32(p+28)!=UINT32_MAX) return false;
        for(uint8_t i=16;i<28;i++) if(p[i]) return false;
        return diagnostic_u32(p+32)==UINT32_MAX;
    }
    if(p[10]>4 || p[11]>1 || diagnostic_u32(p+32)>2000) return false;
    if(!(p[12]&1)) {
        if(diagnostic_u32(p+28)!=UINT32_MAX) return false;
        for(uint8_t i=16;i<28;i++) if(p[i]) return false;
    }
    return true;
}
static bool id_scan_hid(uint8_t *data,uint8_t length) {
    if(!id_scan_request(data,length)) return false;
    uint8_t packet[36];bool local=data[3]==(is_keyboard_left()?0:1);
    id_scan_unavailable(packet,data,local);
    if(local) {
        split_shared_memory_lock();(void)id_scan_copy_locked(data,packet,timer_read32());split_shared_memory_unlock();packet[12]|=2;
    } else if(is_keyboard_master() && is_transport_connected()) {
        uint32_t start=timer_read32();
        if(!transaction_rpc_exec(RPC_PHENOM_LCD_DIAGNOSTICS,32,data,36,packet) || !id_scan_peer_valid(packet,data)) {
            id_scan_unavailable(packet,data,false);
        } else if(!packet[8]) {
            uint32_t elapsed=timer_read32()-start;
            if(diagnostic_add_age(diagnostic_u32(packet+32),elapsed)>2000) {
                id_scan_unavailable(packet,data,false);packet[8]=2;
            } else if(packet[12]&1) diagnostic_put(packet+28,diagnostic_add_age(diagnostic_u32(packet+28),elapsed),4);
        }
    }
    raw_hid_send(packet,32);return true;
}
#endif
