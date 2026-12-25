#include "phenom_module_storage.h"
#include "display/split_display_palette.h"
#include <limits.h>
#include <string.h>

#define BODY_MAGIC 0x444D4850u
#define COMMIT_MAGIC 0x54494D43u
#define ENTRY_SIZE (2u * PHENOM_MODULE_STORE_PAGE_SIZE)
#define ENTRIES_PER_SECTOR (PHENOM_MODULE_STORE_SECTOR_SIZE / ENTRY_SIZE)
#define ENTRY_COUNT (PHENOM_MODULE_STORE_SIZE / ENTRY_SIZE)

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void put32(uint8_t *p, uint32_t v) {
    for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t crc32(const uint8_t *p, size_t size) {
    uint32_t crc=UINT32_MAX;
    while(size--) {
        crc^=*p++;
        for(unsigned bit=0;bit<8;bit++) crc=(crc>>1)^(0xEDB88320u & (0u-(crc&1u)));
    }
    return crc^UINT32_MAX;
}
static bool erased(const uint8_t *p, size_t n) {
    while(n--) if(*p++ != 255) return false;
    return true;
}
void phenom_module_store_defaults(uint8_t out[8]) {
    const uint8_t defaults[8]={0,0,50,50,10,10,0,0};
    if(out) memcpy(out,defaults,8);
}
bool phenom_module_store_values_valid(const uint8_t v[8]) {
    return v && v[0]<=4 && v[1]<=4 && v[2]<=100 && v[3]<=100 && v[4]<=60 && v[5]<=60 && v[6]<=3 && v[7]<=3;
}

void phenom_display_store_defaults(uint8_t out[PHENOM_DISPLAY_SETTINGS_BYTES]) {
    static const uint8_t defaults[PHENOM_DISPLAY_SETTINGS_BYTES] = {
        0,0,20,1,0, 0,0,20,1,0, 1,1, 244,1,244,1, 1,1,0,0,0,0, SPLIT_SCHEME_DEFAULT
    };
    if(out) memcpy(out,defaults,sizeof(defaults));
}
bool phenom_display_store_values_valid(const uint8_t v[PHENOM_DISPLAY_SETTINGS_BYTES]) {
    if(!v) return false;
    for(unsigned i=0;i<10;i++) {
        unsigned kind=i%5;
        if(v[i]>(kind==0?3:kind==2?240:1)) return false;
    }
    for(unsigned i=10;i<PHENOM_DISPLAY_SCHEME_INDEX;i++) {
        if(i==12 || i==14) {
            if((v[i] | (unsigned)v[i+1]<<8)>10000u) return false;
            i++;
        } else if(v[i]>1) return false;
    }
    return v[PHENOM_DISPLAY_SCHEME_INDEX] < SPLIT_SCHEME_COUNT;
}

/* Keep the V1 and V2 CRC positions immutable. V3 adds one checked palette byte. */
enum { DISPLAY_AT = 20, V2_CRC_AT = DISPLAY_AT + PHENOM_DISPLAY_SCHEME_INDEX,
       V3_CRC_AT = DISPLAY_AT + PHENOM_DISPLAY_SETTINGS_BYTES };
typedef struct {
    uint32_t sequence, version;
    unsigned index, free_index;
    uint8_t values[8], display[PHENOM_DISPLAY_SETTINGS_BYTES];
} latest_t;

static phenom_module_store_result_t scan(const phenom_module_store_t *s, latest_t *latest) {
    if(!s || !s->read || !latest) return PHENOM_MODULE_STORE_ERROR;
    bool unknown=false, found=false;
    memset(latest,0,sizeof(*latest));
    latest->free_index=ENTRY_COUNT;
    phenom_module_store_defaults(latest->values);
    phenom_display_store_defaults(latest->display);
    for(unsigned i=0;i<ENTRY_COUNT;i++) {
        uint8_t body[256], commit[256];
        if(!s->read(s->context,i*ENTRY_SIZE,body,sizeof(body)) || !s->read(s->context,i*ENTRY_SIZE+256,commit,sizeof(commit))) return PHENOM_MODULE_STORE_ERROR;
        if (erased(body,sizeof(body)) && erased(commit,sizeof(commit))) {
            if (latest->free_index==ENTRY_COUNT) latest->free_index=i;
            continue;
        }
        uint32_t version=get32(body+4), seq=get32(body+8);
        unsigned crc_at=version==3?V3_CRC_AT:version==2?V2_CRC_AT:DISPLAY_AT;
        uint32_t crc=get32(body+crc_at);
        uint8_t display[PHENOM_DISPLAY_SETTINGS_BYTES];
        phenom_display_store_defaults(display);
        if (version >= 2 && version <= 3) memcpy(display, body+DISPLAY_AT, crc_at-DISPLAY_AT);
        if(get32(body)!=BODY_MAGIC || version<1 || version>3 || seq==0 || seq==UINT32_MAX || !phenom_module_store_values_valid(body+12) || crc32(body,crc_at)!=crc || !phenom_display_store_values_valid(display)) {
            unknown=true;
            continue;
        }
        if(get32(commit)!=COMMIT_MAGIC || get32(commit+4)!=seq || get32(commit+8)!=crc) {
            // Recover only our first verified body and an erased or partially
            // programmed matching commit. Never erase such a slot on retry.
            uint8_t expected[12];
            put32(expected,COMMIT_MAGIC); put32(expected+4,seq); put32(expected+8,crc);
            bool first=seq==1 && erased(body+crc_at+4,sizeof(body)-crc_at-4) && erased(commit+sizeof(expected),sizeof(commit)-sizeof(expected));
            for(unsigned j=0;j<sizeof(expected);++j) first &= (commit[j]&expected[j])==expected[j];
            unknown |= !first;
            continue;
        }
        if(found && seq==latest->sequence && (latest->version!=version || memcmp(latest->values,body+12,8) || memcmp(latest->display,display,sizeof(latest->display)))) return PHENOM_MODULE_STORE_ERROR;
        if(!found || seq>latest->sequence) {
            latest->sequence=seq; latest->version=version; latest->index=i;
            memcpy(latest->values,body+12,8);
            memcpy(latest->display,display,sizeof(latest->display));
            found=true;
        }
    }
    return found ? PHENOM_MODULE_STORE_VALID : (unknown || latest->free_index==ENTRY_COUNT ? PHENOM_MODULE_STORE_ERROR : PHENOM_MODULE_STORE_EMPTY);
}
phenom_module_store_result_t phenom_module_store_load(const phenom_module_store_t *s,uint8_t out[8]) {
    if(!out) return PHENOM_MODULE_STORE_ERROR;
    latest_t latest;
    phenom_module_store_result_t result=scan(s,&latest);
    if(result!=PHENOM_MODULE_STORE_ERROR) memcpy(out,latest.values,8);
    return result;
}

/* 1 erased, 0 occupied, -1 I/O/argument error: never erase on an unknown read. */
static int range_erased(const phenom_module_store_t *s,uint32_t off,size_t n) {
    uint8_t page[256];
    if(off>PHENOM_MODULE_STORE_SIZE || n>PHENOM_MODULE_STORE_SIZE-off || n%256) return -1;
    while(n) {
        if(!s->read(s->context,off,page,sizeof(page))) return -1;
        if(!erased(page,sizeof(page))) return 0;
        off+=256; n-=256;
    }
    return 1;
}
static bool program_verified(const phenom_module_store_t *s,uint32_t off,const uint8_t page[256]) {
    uint8_t actual[256];
    return off<=PHENOM_MODULE_STORE_SIZE-256 && off%256==0 && s->program_page(s->context,off,page) && s->read(s->context,off,actual,sizeof(actual)) && !memcmp(page,actual,sizeof(actual));
}

static bool save(const phenom_module_store_t *s,const uint8_t *module,const uint8_t *display) {
    if(!s || !s->read || !s->erase_sector || !s->program_page) return false;
    latest_t latest;
    phenom_module_store_result_t state=scan(s,&latest);
    if(state==PHENOM_MODULE_STORE_ERROR) return false;
    if(state==PHENOM_MODULE_STORE_VALID && (!module || !memcmp(latest.values,module,8)) && (!display || !memcmp(latest.display,display,sizeof(latest.display)))) return true;
    if(latest.sequence>=UINT32_MAX-1u) return false;
    unsigned slot=latest.free_index;
    if(state==PHENOM_MODULE_STORE_VALID) {
        unsigned sector=latest.index/ENTRIES_PER_SECTOR;
        slot=latest.index+1;
        int free_slot=0;
        if(slot/ENTRIES_PER_SECTOR==sector) {
            free_slot=range_erased(s,slot*ENTRY_SIZE,ENTRY_SIZE);
            if(free_slot<0) return false;
        }
        if(slot/ENTRIES_PER_SECTOR!=sector || free_slot==0) {
            /* Never erase the sector holding the newest verified record. */
            unsigned other=1u-sector;
            uint32_t off=other*PHENOM_MODULE_STORE_SECTOR_SIZE;
            if(!s->erase_sector(s->context,off) || range_erased(s,off,PHENOM_MODULE_STORE_SECTOR_SIZE)!=1) return false;
            slot=other*ENTRIES_PER_SECTOR;
        }
    }
    if(slot>=ENTRY_COUNT || range_erased(s,slot*ENTRY_SIZE,ENTRY_SIZE)!=1) return false;
    uint8_t body[256], commit[256];
    memset(body,255,sizeof(body)); memset(commit,255,sizeof(commit));
    uint32_t seq=latest.sequence+1;
    if(module) memcpy(latest.values,module,8);
    if(display) memcpy(latest.display,display,sizeof(latest.display));
    uint32_t version=latest.display[PHENOM_DISPLAY_SCHEME_INDEX] ? 3 : (display || latest.version>=2 ? 2 : 1);
    unsigned crc_at=version==3?V3_CRC_AT:version==2?V2_CRC_AT:DISPLAY_AT;
    put32(body,BODY_MAGIC); put32(body+4,version); put32(body+8,seq); memcpy(body+12,latest.values,8);
    if(version>=2) memcpy(body+DISPLAY_AT,latest.display,crc_at-DISPLAY_AT);
    uint32_t crc=crc32(body,crc_at); put32(body+crc_at,crc);
    put32(commit,COMMIT_MAGIC); put32(commit+4,seq); put32(commit+8,crc);
    uint32_t off=slot*ENTRY_SIZE;
    if(!program_verified(s,off,body) || !program_verified(s,off+256,commit)) return false;
    latest_t confirmed;
    return scan(s,&confirmed)==PHENOM_MODULE_STORE_VALID && confirmed.sequence==seq && confirmed.version==version && !memcmp(confirmed.values,latest.values,8) && !memcmp(confirmed.display,latest.display,sizeof(latest.display));
}
bool phenom_module_store_save(const phenom_module_store_t *s,const uint8_t v[8]) {
    return phenom_module_store_values_valid(v) && save(s,v,NULL);
}
phenom_module_store_result_t phenom_display_store_load(const phenom_module_store_t *s,uint8_t out[PHENOM_DISPLAY_SETTINGS_BYTES]) {
    if(!out) return PHENOM_MODULE_STORE_ERROR;
    latest_t latest;
    phenom_module_store_result_t result=scan(s,&latest);
    if(result!=PHENOM_MODULE_STORE_ERROR) memcpy(out,latest.display,sizeof(latest.display));
    return result;
}
bool phenom_display_store_save(const phenom_module_store_t *s,const uint8_t v[PHENOM_DISPLAY_SETTINGS_BYTES]) {
    return phenom_display_store_values_valid(v) && save(s,NULL,v);
}
