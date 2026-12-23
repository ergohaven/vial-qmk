// Only hardware boundaries replaced; production SDA turnaround/probe compiled verbatim.
#include "phenom_lcd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned reads, outputs, forbidden, releases;
static uint32_t replies[2];
static bool input, dc;
static unsigned txs, max_tx, pixels, lit_pixels;
static uint8_t bl, command, madctl;
static bool fail_tx;
static unsigned observed;
static uint32_t observed_a, observed_b;
static bool observed_accepted;
void phenom_lcd_probe_observe(uint32_t a, uint32_t b, bool accepted) {
    assert(reads==50 && input && !dc); // after both actual GPIO replies
    observed++; observed_a=a; observed_b=b; observed_accepted=accepted;
}
void phenom_lcd_output(uint8_t pin, bool high) {
    (void)high; ++outputs;
    if (pin==23 || pin==24) ++forbidden;
    if (pin==8) dc=high;
    if (pin==11) input=false;
}
void phenom_lcd_input(uint8_t pin) { if(pin==11) input=true; else assert(pin==23 || pin==24); }
bool phenom_lcd_read(uint8_t pin) {
    assert(pin==11 && input && !dc); assert(reads<50);
    unsigned bit=reads++;
    return (replies[bit/25] >> (24-bit%25)) & 1;
}
void phenom_lcd_delay_us(uint16_t us) {assert(us<=10);}
bool phenom_lcd_tx(bool data, const uint8_t *bytes, uint16_t count) {
    assert(count && count<=560); ++txs; if(count>max_tx) max_tx=count;
    if(!data) {assert(count==1); command=*bytes;}
    else if(command==0x36) madctl=*bytes;
    else if(command==0x2c) {pixels+=count/2; for(unsigned i=0;i<count;i+=2) if(bytes[i]==255 && bytes[i+1]==255) ++lit_pixels;}
    return !fail_tx;
}
void phenom_lcd_backlight(uint8_t p) {bl=p;}
static void tick(uint32_t now, uint8_t rot) {phenom_lcd_task(now, 37, 1, rot, 3, "Work", true, true, 0);}
void phenom_lcd_bus_release(void) {++releases;}
extern bool phenom_lcd_probe_snapshot(phenom_lcd_probe_snapshot_t *) __attribute__((weak));
int main(void) {
    bool (*volatile snapshot)(phenom_lcd_probe_snapshot_t *)=phenom_lcd_probe_snapshot;
    phenom_lcd_probe_snapshot_t record={0};
    assert(snapshot && "read-only RAM snapshot API must exist without probing");
    assert(!snapshot(NULL));
    assert(!snapshot(&record) && !record.valid && record.result==PHENOM_LCD_PROBE_NONE && !record.attempts && !record.first_id && !record.second_id);
    assert(!reads && !outputs && !releases);
    // ST7789V3 datasheet pp51/124: ONE dummy CLOCK, DC remains LOW for serial RDDID.
    replies[0]=replies[1]=0x00858552;
    assert(phenom_lcd_probe() && "positive repeated actual ID must acquire display");
    assert(observed==1 && observed_a==0x858552 && observed_b==0x858552 && observed_accepted && "diagnostic must originate from actual probe replies");
    assert(snapshot(&record) && record.valid && record.attempts==1 && record.first_id==0x858552 && record.second_id==0x858552 && record.result==PHENOM_LCD_PROBE_ACCEPT);
    assert(reads==50 && outputs && !forbidden && input && releases==1);
    for(unsigned k=0;k<4;k++) {
        reads=0; forbidden=0;
        replies[0]= k==0?0:k==1?0xffffffff:0x00858552;
        replies[1]= k==2?0x00858553:k==3?0x00ffffff:replies[0];
        assert(!phenom_lcd_probe()); assert(!forbidden && input);
        assert(observed==k+2 && observed_a==(replies[0]&0xffffffu) && observed_b==(replies[1]&0xffffffu) && !observed_accepted);
        assert(snapshot(&record) && record.valid && record.attempts==k+2 && record.first_id==observed_a && record.second_id==observed_b);
        assert(record.result==(k<2 ? PHENOM_LCD_PROBE_NO_DATA : PHENOM_LCD_PROBE_MISMATCH));
    }
    reads=0; replies[0]=replies[1]=0x1123456; // dummy high is not part of either ID
    assert(!phenom_lcd_probe() && snapshot(&record));
    assert(record.first_id==0x123456 && record.second_id==0x123456 && record.attempts==6 && record.result==PHENOM_LCD_PROBE_UNEXPECTED);
    unsigned saved_outputs=outputs, saved_releases=releases;
    record.first_id=0; // caller cannot mutate the retained record
    for(unsigned i=0;i<1000;i++) assert(snapshot(&record));
    assert(record.first_id==0x123456 && record.attempts==6 && reads==50 && outputs==saved_outputs && releases==saved_releases);
    puts("PASS: RAM snapshot is initially invalid, exact raw replies/result/count, read-only/no-probe, dummy masked, independent of ownership");
    puts("PASS: repeated positive ID, high-Z turnaround, no RESET/BL writes; zero/FF/mismatch rejected");
    phenom_lcd_select(true, 0);
    assert(phenom_lcd_owned() && "selected display owns GPIO before reset");
    tick(0,0); assert(forbidden && !bl && !txs);
    tick(9,0); assert(!txs);
    tick(10,0); tick(129,0); assert(!txs);
    tick(130,0); assert(command==0x11 && !bl);
    tick(249,0); assert(command==0x11 && !bl);
    for(unsigned t=250;t<600;t++) tick(t,0);
    assert(pixels==240*280 && lit_pixels && max_tx==480 && bl==37);
    unsigned stable=txs; tick(601,0); assert(txs==stable);
    phenom_lcd_task(602,37,1,0,4,"Code",true,true,602);
    assert(bl==37 && "ordinary layer/name redraw must not black out backlight");
    for(unsigned t=603;t<903;t++) tick(t,0);
    tick(60000,0); assert(!bl);
    phenom_lcd_task(60001,51,1,0,3,"Work",true,true,60001); assert(bl==51);
    for(unsigned rot=1;rot<4;rot++) {
        pixels=0;
        for(unsigned t=0;t<300;t++) tick(61000+rot*1000+t,rot);
        assert(pixels==240*280);
        assert(madctl==(rot==1?0x60:rot==2?0xc0:0xa0));
    }
    fail_tx=true; tick(70000,0); assert(!bl); fail_tx=false;
    phenom_lcd_select(false,70001); assert(!phenom_lcd_owned() && !bl);
    stable=txs; tick(70002,0); assert(txs==stable);
    puts("PASS: staged startup, bounded nonempty full raster, idle/no-redraw, timeout/wake, rotations, TX fail dark, release");
}
