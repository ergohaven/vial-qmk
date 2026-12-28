// SPDX-License-Identifier: GPL-2.0-or-later
#include "phenom_lcd.h"
#include <string.h>
#define DC 8
#define CS 9
#define CLK 10
#define SDA 11
#define RESET 23
static void probe_write(uint8_t byte) {
    for (uint8_t i=0; i<8; ++i) {
        phenom_lcd_output(CLK, false);
        phenom_lcd_output(SDA, (byte & 0x80) != 0);
        phenom_lcd_delay_us(2);
        phenom_lcd_output(CLK, true);
        phenom_lcd_delay_us(2);
        byte <<= 1;
    }
}
static uint32_t probe_read_id(void) {
    phenom_lcd_output(CS, true);
    phenom_lcd_output(CLK, false);
    phenom_lcd_output(DC, false);
    phenom_lcd_output(CS, false);
    probe_write(0x04); // RDDID, NOT a reset/init command.
    phenom_lcd_output(CLK, false);
    phenom_lcd_input(SDA); // high impedance BEFORE clocking reply
    // Serial RDDID differs from parallel reads: hold DC LOW, one dummy
    // clock then 24 ID bits (ST7789V3 datasheet figure16 p51, RDDID p124).
    uint32_t value=0;
    for (uint8_t i=0; i<25; ++i) {
        phenom_lcd_output(CLK, false);
        phenom_lcd_delay_us(2);
        phenom_lcd_output(CLK, true);
        value=(value<<1) | phenom_lcd_read(SDA);
        phenom_lcd_delay_us(2);
    }
    phenom_lcd_output(CS, true);
    return value & 0x00ffffffu;
}
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
static phenom_lcd_id_scan_t id_scan;
static bool id_scan_armed, id_scan_closed;
void phenom_lcd_id_scan_arm(bool owner_free_auto, uint32_t now) {
    if(id_scan_closed) return;
    if(!owner_free_auto) {id_scan_closed=true;id_scan_armed=false;return;}
    id_scan_armed=true;id_scan.captured_at=now;
}
bool phenom_lcd_id_scan_snapshot(phenom_lcd_id_scan_t *out) {
    if(!out) return false;
    *out=id_scan;return out->valid;
}
static uint32_t id_scan_read(uint8_t command,uint8_t half,uint8_t delay) {
    phenom_lcd_output(CS,true);phenom_lcd_output(CLK,false);
    phenom_lcd_output(DC,false);phenom_lcd_output(CS,false);
    for(uint8_t i=0;i<8;i++) {
        phenom_lcd_output(CLK,false);phenom_lcd_output(SDA,(command & (0x80u>>i))!=0);
        phenom_lcd_delay_us(half);phenom_lcd_output(CLK,true);phenom_lcd_delay_us(half);
    }
    phenom_lcd_output(CLK,false);phenom_lcd_input(SDA);
    uint32_t value=0;uint8_t bits=command==4?25:8;
    for(uint8_t i=0;i<bits;i++) {
        phenom_lcd_output(CLK,false);phenom_lcd_delay_us(half);
        phenom_lcd_output(CLK,true);
        if(delay) phenom_lcd_delay_us(delay);
        value=(value<<1)|phenom_lcd_read(SDA);
        phenom_lcd_delay_us(half-delay);
    }
    phenom_lcd_output(CS,true);return value & 0xffffffu;
}
static bool id_scan_capture(uint32_t a,uint32_t b) {
    if(!id_scan_armed || id_scan_closed) return false;
    // DA..DC are LCD reads but potentially sensor WRITES. Never send them to
    // blank, unknown or mismatched baseline devices, nor an existing owner.
    if(phenom_lcd_owned()) {id_scan_armed=false;id_scan_closed=true;return false;}
    // A blank/unstable power-up reply is not an owner transition. Wait for the
    // first eligible ordinary Auto pair; do not issue extra electrical probes.
    if(a!=b || (a!=0x8181b3u && a!=0x858552u)) return false;
    id_scan_armed=false;id_scan_closed=true;
    id_scan.id[0][0]=a;id_scan.id[0][1]=b;
    for(uint8_t page=0;page<3;page++) {
        uint8_t half=page?8:2, delay=page==2?4:0;
        if(page) for(uint8_t repeat=0;repeat<2;repeat++) id_scan.id[page][repeat]=id_scan_read(4,half,delay);
        for(uint8_t command=0xda;command<=0xdc;command++) {
            for(uint8_t repeat=0;repeat<2;repeat++) {
                id_scan.registers[page][repeat]=(id_scan.registers[page][repeat]<<8)|id_scan_read(command,half,delay);
            }
        }
    }
    id_scan.valid=true;return true;
}
#endif
static phenom_lcd_probe_snapshot_t probe_snapshot;
bool phenom_lcd_probe_snapshot(phenom_lcd_probe_snapshot_t *out) {
    if (!out) return false;
    *out=probe_snapshot;
    return out->valid;
}
bool phenom_lcd_probe(void) {
    // GP23/24 may be encoder contacts grounded by the user: never drive here.
    phenom_lcd_bus_release();
    uint32_t a=probe_read_id(), b=probe_read_id();
    bool accepted=a==0x858552u && b==a;
#ifdef PHENOM_LCD_ID_SCAN_ENABLE
    bool fresh_scan=id_scan_capture(a,b);
    // Observed on the user's LCD with disconnected/reconnected controls and
    // independent DA/DB/DC agreement at all three timings. Qualify only a
    // freshly authorized scan, never an arbitrary or historical nonzero ID.
    if(!accepted && fresh_scan && a==0x8181b3u && b==a) {
        accepted=true;
        for(uint8_t page=0;page<3;page++) for(uint8_t repeat=0;repeat<2;repeat++) {
            if(id_scan.id[page][repeat]!=a || id_scan.registers[page][repeat]!=a) accepted=false;
        }
    }
#endif
    bool a_blank=a==0 || a==0xffffffu, b_blank=b==0 || b==0xffffffu;
    probe_snapshot.first_id=a;
    probe_snapshot.second_id=b;
    if (probe_snapshot.attempts < UINT32_MAX) ++probe_snapshot.attempts;
    probe_snapshot.result=accepted ? PHENOM_LCD_PROBE_ACCEPT :
        (a_blank && b_blank) ? PHENOM_LCD_PROBE_NO_DATA :
        a!=b ? PHENOM_LCD_PROBE_MISMATCH : PHENOM_LCD_PROBE_UNEXPECTED;
    probe_snapshot.valid=true;
    phenom_lcd_probe_observe(a,b,accepted);
    return accepted;
}
static bool owned;
static uint8_t stage;
static bool frame_visible;
#ifdef PHENOM_LCD_QP_REFRESH
static bool strip_retry_pending;
#endif
#ifdef PHENOM_LCD_SM62_MODES
static bool was_blank;
#endif
static uint32_t stage_time;
bool phenom_lcd_owned(void) { return owned; }
void phenom_lcd_select(bool selected, uint32_t now) {
    if (selected==owned) return;
    if (!selected) {
        phenom_lcd_backlight(0);
        phenom_lcd_bus_release();
        phenom_lcd_input(RESET);
        phenom_lcd_input(24);
    }
    owned=selected;
    stage=0;
    stage_time=now;
}
static uint16_t row;
static uint8_t drawn_rotation=255, drawn_layer=255;
static bool drawn_master, drawn_connected;
static char drawn_name[25];
typedef struct {uint8_t lang, mac, mods, leds, caps_word, valid;} home_status_t;
static home_status_t status, drawn_status;
void phenom_lcd_set_status(uint8_t lang, bool mac, uint8_t mods, uint8_t leds, bool caps_word, bool valid) {
    status=(home_status_t){lang,mac,mods,leds,caps_word,valid};
}
static bool command_data(uint8_t cmd, const uint8_t *bytes, uint16_t count) {
    return phenom_lcd_tx(false,&cmd,1) && (!count || phenom_lcd_tx(true,bytes,count));
}
#ifdef PHENOM_LCD_SM62_ENABLE
#include "phenom_sm62/clock_view.h"
#ifdef PHENOM_LCD_SM62_MODES
extern void phenom_sm62_poll(uint32_t now);
extern bool phenom_sm62_modes_due(uint32_t now);
extern void phenom_sm62_pause_animations(void);
#endif
static phenom_clock_view_t desired_clock = {.hours = UINT8_MAX}, drawn_clock;
void phenom_lcd_set_clock(phenom_clock_view_t clock) { desired_clock = clock; }
extern bool phenom_sm62_render(uint32_t,uint8_t,uint8_t,const char *,uint8_t,bool,uint8_t,uint8_t,bool,bool);
extern bool phenom_sm62_busy(void);
extern bool phenom_sm62_clock_due(uint32_t now);
extern void phenom_sm62_reset(void);
bool phenom_lcd_render_flush(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *pixels) {
    const bool landscape = drawn_rotation & 1;
    const unsigned panel_width = landscape ? 280u : 240u;
    if (!width || !height || (unsigned)x + width > panel_width ||
        (unsigned)y + height > (landscape ? 240u : 280u) ||
#ifdef PHENOM_LCD_QP_REFRESH
        (unsigned)width * height > PHENOM_LCD_STRIP_MAX_PIXELS
#else
        (unsigned)width * height > 2u * panel_width || height > PHENOM_LCD_STRIP_MAX_ROWS
#endif
    ) return false;
    const uint16_t x0 = x + (landscape ? 20 : 0), x1 = x0 + width - 1;
    const uint16_t y0 = y + (landscape ? 0 : 20), y1 = y0 + height - 1;
    const uint8_t window[] = {0x2a, x0 >> 8, x0, x1 >> 8, x1,
                              0x2b, y0 >> 8, y0, y1 >> 8, y1, 0x2c};
    return phenom_lcd_tx_strip(window, pixels, width * height * 2);
}
#else
// Legacy native lifecycle oracle only. Not compiled into Phenom rev1 firmware.
// Readable 3x5 ASCII, scaled 4x; unsupported UTF-8 bytes render '?' rather than indexing outside the font.
static uint16_t glyph(char c) {
    static const uint16_t font[] = {
        31599,11415,29671,29647,23497,31183,31215,29257,31727,31695,
        11245,27566,31015,27502,31143,31140,31087,23533,29847,4719,
        23469,18727,24557,27501,31599,31716,31609,27565,31183,29842,
        23407,23402,23549,23213,23186,29351
    };
    if(c>='a' && c<='z') c-='a'-'A';
    if(c>='0' && c<='9') return font[c-'0'];
    if(c>='A' && c<='Z') return font[10+c-'A'];
    return c==' '?0:29314;
}
static bool label_pixel(const char *text, uint16_t x, uint16_t y, uint16_t left, uint16_t top, uint8_t scale) {
    if(y<top || y>=top+5*scale || x<left) return false;
    uint16_t column=(x-left)/(4*scale), gx=((x-left)%(4*scale))/scale, gy=(y-top)/scale;
    size_t len=strlen(text);
    if(column>=len || gx>=3) return false;
    return (glyph(text[column]) >> (14-(gy*3+gx))) & 1;
}
static bool text_pixel(const char *text, uint16_t x, uint16_t y, uint16_t top) {
    return label_pixel(text,x,y,16,top,4);
}
#endif // legacy native oracle
void phenom_lcd_task(uint32_t now, uint8_t brightness, uint8_t timeout_minutes, uint8_t rotation, uint8_t layer, const char *name, bool master, bool connected, uint32_t activity) {
    if(!owned) return;
#ifdef PHENOM_LCD_SM62_MODES
    phenom_sm62_poll(now);
#endif
    if(stage==0) {
        frame_visible=false;
#ifdef PHENOM_LCD_QP_REFRESH
        strip_retry_pending=false;
#endif
        phenom_lcd_backlight(0); phenom_lcd_output(RESET,false); stage=1; stage_time=now; return;
    }
    if(stage==1) {
        if(now-stage_time<10) return;
        phenom_lcd_output(RESET,true); stage=2; stage_time=now; return;
    }
    if(stage==2) {
        if(now-stage_time<120) return;
        if(!command_data(0x11,NULL,0)) goto failed;
        stage=3; stage_time=now; return;
    }
    if(stage==3) {
        if(now-stage_time<120) return;
        uint8_t fmt=0x55;
        if(!command_data(0x3a,&fmt,1) || !command_data(0x21,NULL,0) || !command_data(0x29,NULL,0)) goto failed;
        stage=4; row=0; drawn_rotation=255; drawn_layer=255;
#ifdef PHENOM_LCD_SM62_ENABLE
        phenom_sm62_reset(); // New GRAM after reset/reacquire must receive a full hidden frame.
        return; // Initialization commands are their own bounded service quantum.
#endif
    }
    if(stage!=4) return;
    // A freshly synced input timestamp can be slightly ahead of the peer
    // clock. Treat the unsigned underflow as recent activity, as in the
    // shared ErgoHaven display timeout. Real elapsed time can still wrap.
    const uint32_t idle_ms = now - activity;
    const bool idle_timed_out = timeout_minutes && idle_ms <= UINT32_MAX - 1000u && idle_ms >= (uint32_t)timeout_minutes * 60000u;
#ifdef PHENOM_LCD_SM62_MODES
    if (!brightness || idle_timed_out) {
        was_blank = true;
        phenom_sm62_pause_animations();
        phenom_lcd_backlight(0);
        return;
    }
    if (was_blank) {
        was_blank = false;
        // Drop the pre-sleep strip lease. Keep the panel dark until a fresh
        // frame has reached GRAM, even if the current scene has no damage.
        frame_visible = false;
        row = 0;
        phenom_sm62_reset();
    }
#endif
    rotation &= 3;
    char current_name[25]={0};
    if(name) {strncpy(current_name,name,sizeof(current_name)-1);}
    bool clock_changed = false;
#ifdef PHENOM_LCD_SM62_ENABLE
    clock_changed = memcmp(&drawn_clock, &desired_clock, sizeof(drawn_clock)) != 0;
    if (clock_changed) {
        drawn_clock = desired_clock;
        phenom_sm62_set_clock(drawn_clock);
    }
#endif
    if(clock_changed || drawn_rotation!=rotation || drawn_layer!=layer || drawn_master!=master || drawn_connected!=connected || strcmp(drawn_name,current_name) || memcmp(&drawn_status,&status,sizeof(status))) {
        uint8_t madctl[]={0,0x60,0xc0,0xa0};
        if(drawn_rotation!=rotation) {
            frame_visible=false;
            phenom_lcd_backlight(0);
            if(!command_data(0x36,&madctl[rotation],1)) goto failed;
#ifdef PHENOM_LCD_SM62_ENABLE
            drawn_rotation=rotation;row=0;
            return; // Do not add a row transfer to the controller-command quantum.
#endif
        }
        drawn_rotation=rotation; drawn_layer=layer; drawn_master=master; drawn_connected=connected;
        memcpy(drawn_name,current_name,sizeof(drawn_name)); row=0;
        drawn_status=status;
    }
    bool landscape=rotation & 1;
    uint16_t width=landscape?280:240, height=landscape?240:280;
#ifdef PHENOM_LCD_SM62_ENABLE
#ifdef PHENOM_LCD_SM62_MODES
    if (phenom_sm62_modes_due(now)) row=0;
#else
    if (brightness && !idle_timed_out && phenom_sm62_clock_due(now)) row=0;
#endif
#endif
    if(row<height) {
#ifdef PHENOM_LCD_SM62_ENABLE
        (void)width;
        if(!phenom_sm62_render(now,rotation,layer,drawn_name,status.lang,status.mac,status.mods,status.leds,status.caps_word,status.valid)) {
#ifdef PHENOM_LCD_QP_REFRESH
            // The refresh owner kept the failed window pending. Let input and
            // split service run, then retry it once without blanking a lit panel.
            // A second failure, or a failure before a full frame, resets as before.
            if (owned && frame_visible && !strip_retry_pending) {
                strip_retry_pending=true;
                return;
            }
#endif
            goto failed;
        }
#ifdef PHENOM_LCD_QP_REFRESH
        strip_retry_pending=false;
#endif
        if(!phenom_sm62_busy()) row=height;
#else
        // ST7789 240x320 GRAM, centered 240x280 active panel: 20px short-axis offset.
        uint16_t x0=landscape?20:0, y0=row+(landscape?0:20), x1=x0+width-1;
        uint8_t xs[]={x0>>8,x0,x1>>8,x1}, ys[]={y0>>8,y0,y0>>8,y0};
        uint8_t strip[560];
        char title[]="LAYER 00";
        title[6]=drawn_status.valid?'0'+layer/10%10:'?'; title[7]=drawn_status.valid?'0'+layer%10:'?';
        char first[14]={0};
        const char *label=drawn_status.valid?drawn_name:"NO MASTER";
        size_t length=strlen(label); if(length>13) length=13;
        memcpy(first,label,length);
        const char *second=drawn_status.valid && strlen(drawn_name)>13?drawn_name+13:"";
        for(uint16_t x=0;x<width;x++) {
            bool ink=text_pixel("PHENOM",x,row,12) || text_pixel(title,x,row,40) || text_pixel(first,x,row,68) || text_pixel(second,x,row,92) || text_pixel(drawn_status.valid?(drawn_status.lang==1?"RU":"EN"):"??",x,row,124) || label_pixel(drawn_status.valid?(drawn_status.mac?"MAC":"WIN"):"???",x,row,112,124,4) || label_pixel(master?"USB":"PEER",x,row,16,220,2) || label_pixel(connected?"LINK OK":"NO LINK",x,row,80,220,2);
            uint16_t color=ink?0xffff:0x0841;
            static const char *const mods[]={"CTRL","ALT","SHIFT","GUI"};
            static const uint8_t masks[]={0x11,0x44,0x22,0x88};
            static const char *const locks[]={"CAP","NUM","SCR","CW"};
            for(uint8_t i=0;i<4;i++) {
                if(label_pixel(mods[i],x,row,16+i*56,156,2)) color=drawn_status.valid && (drawn_status.mods&masks[i])?0x07ff:0x528a;
                bool active=i==3?drawn_status.caps_word:(drawn_status.leds & (i==0?2:i==1?1:4));
                if(label_pixel(locks[i],x,row,16+i*56,188,2)) color=drawn_status.valid && active?0x07ff:0x528a;
            }
            strip[x*2]=color>>8; strip[x*2+1]=color;
        }
        if(!command_data(0x2a,xs,4) || !command_data(0x2b,ys,4) || !command_data(0x2c,strip,width*2)) goto failed;
        row++;
#endif
    }
    if(row==height) frame_visible=true;
    phenom_lcd_backlight(!frame_visible || idle_timed_out ? 0 : (brightness<=100?brightness:100));
    return;
failed:
    phenom_lcd_backlight(0);
    stage=0; stage_time=now; // bounded staged retry, never a spin loop
}
