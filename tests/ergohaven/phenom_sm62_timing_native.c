// SPDX-License-Identifier: GPL-2.0-or-later
// Appended after the existing LCD SPI/panel test boundary.
#include <lvgl.h>
extern void phenom_lcd_set_display_settings(const uint8_t settings[22], bool left);
extern void phenom_lcd_set_media(bool,const char *,const char *,uint32_t,uint32_t,uint32_t);
extern void ref_init(uint32_t time);
extern void ref_restart_idle(uint32_t time);
extern unsigned ref_turn(uint32_t time, const uint8_t settings[22], bool pressed, bool frame);
extern uint32_t ref_tick(uint32_t time);

static bool local, peer;
static uint8_t brightness=100;
static unsigned failures, checks;
static uint8_t settings[22] = {0,0,20,1,0, 0,0,20,1,0, 1,1,0,0,0,0, 1,1};

bool phenom_sm62_matrix_on(uint8_t row, uint8_t col) {
    return (row==3 && col==5 && local) || (row==6 && col==0 && peer);
}
uint16_t phenom_sm62_keycode(uint8_t layer,uint8_t row,uint8_t col) {return 4+(layer+row+col)%26;}
void phenom_sm62_keycode_str(char *text,uint16_t code) {snprintf(text,32,"%c",'A'+code-4);}

static void turn(uint32_t now) {
    unsigned start=transfers;
    phenom_lcd_set_display_settings(settings,true); // normal runtime reapplies this snapshot each turn
    phenom_lcd_task(now,brightness,0,0,12,"MAIN",true,true,now);
    assert(transfers-start<=12);
}
static void settle(uint32_t now) {for (unsigned i=0;i<600;i++) turn(now);}
static void apply(void) {phenom_lcd_set_display_settings(settings,true);}
static void check(bool actual, bool expected, const char *test) {
    ++checks;
    if (actual != expected) {++failures; fprintf(stderr,"FAIL %s: Phenom=%d SM62=%d\n",test,actual,expected);}
}
static void clock_at(uint32_t now, const char *test) {
    unsigned ref=ref_turn(now,settings,local,true);
    settle(now);
    check(!memcmp(before,raster,sizeof(raster)), ref==0, test);
}

int main(void) {
    status(0,false,0,0,false,true);
    apply(); phenom_lcd_select(true,0);
    turn(0);turn(10);turn(130);settle(250);
    assert(bl==100);
    memcpy(before,raster,sizeof(raster));
    ref_init(250);
    peer=true;clock_at(300,"peer-only press does not wake Layout");peer=false;

    local=true;clock_at(310,"local press enters Layout");
    clock_at(900,"held key outlives zero configured hold");
    local=false;clock_at(901,"release keeps Layout");
    clock_at(951,"color fade ends independently of the view");
    clock_at(997,"96ms old cutoff is still inside shipping release tail");
    clock_at(1066,"one ms before 166ms release expiry");
    clock_at(1067,"166ms release expiry returns to Clock");

    // Exercise the post-tail hold through 32-bit wrap with the real LCD task.
    const uint32_t press=UINT32_MAX-40U;
    local=true;clock_at(press,"local press before timer wrap");
    local=false;clock_at(press+1,"local release before timer wrap");
    clock_at(press+166,"release tail survives timer wrap");
    clock_at(press+167,"release tail expires across timer wrap");

    // Complete a full-screen Layout with an artificially slow transport.
    // SM62 holds for 32ms after final flush, not after the first row or scene selection.
    uint32_t p=200;
    local=true;assert(ref_turn(p,settings,local,false)==2);turn(p);
    local=false;assert(ref_turn(p+1,settings,local,false)==2);turn(p+1);
    clock_at(p+300,"late final frame is still Layout");
    clock_at(p+331,"31ms after final frame is still Layout");
    clock_at(p+332,"32ms after final frame returns to Clock without rebasing release");

    // An idle timeout setting edit starts an independent idle epoch. It must
    // not clear a recent local edge and shorten the configured keymap hold.
    settings[12]=0xf4;settings[13]=1;apply();
    local=true;clock_at(550,"press with configured 500ms hold");
    local=false;clock_at(551,"release with configured 500ms hold");
    settings[2]=1;apply();ref_restart_idle(800);
    clock_at(800,"idle timeout edit preserves local keymap hold");
    clock_at(1050,"configured hold survives until expiry");
    clock_at(1051,"configured hold expires exactly");
    settings[1]=1;apply();ref_restart_idle(1200);
    clock_at(1200,"explicit idle enable arms a fresh interval");
    clock_at(2199,"idle Orbit waits through 999ms after explicit enable");
    clock_at(2200,"idle Orbit begins at 1000ms after explicit enable");
    settings[0]=3;apply();
    assert(ref_turn(2201,settings,local,true)==3); // idle Orbit overrides unheld Layout
    unsigned tx=transfers;
    settle(2201);
    check(transfers==tx,true,"mode edit neither resets idle clock nor interrupts active idle Orbit");
    local=true;clock_at(2210,"local press still overrides Orbit in configured Layout mode");
    local=false;clock_at(2211,"configured Layout release");
    clock_at(3210,"configured Layout remains visible before local idle timeout");
    assert(ref_turn(3211,settings,local,true)==3);
    tx=transfers;settle(3211);
    check(transfers>tx,true,"idle Orbit resumes after configured Layout local idle timeout");

    settings[0]=1;settings[1]=0;apply();
    phenom_lcd_set_media(true,"Long scrolling title whose text exceeds the viewport width", "",45,150,3300);
    settle(3300);
    ref_tick(3300);
    uint32_t tick_before=lv_tick_get();
    settle(3470);
    check(lv_tick_get()-tick_before==ref_tick(3470),true,"visible Player does not lose elapsed time between row leases");
    tick_before=lv_tick_get();
    brightness=0;settle(3480);settle(9000);
    check(!bl && lv_tick_get()==tick_before,true,"dark panel does not advance the marquee");
    brightness=100;settle(9001);
    check(bl==100 && lv_tick_get()==tick_before,true,"wake does not count the dark interval");
    ref_tick(9001);settle(9031);
    check(lv_tick_get()-tick_before==ref_tick(9031),true,"marquee uses LVGL's 30ms interval after wake");

    printf("%u timing comparisons, %u failures (pinned SM62 vs Phenom LCD)\n",checks,failures);
    return failures!=0;
}
