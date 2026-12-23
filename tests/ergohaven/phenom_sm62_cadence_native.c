// SPDX-License-Identifier: GPL-2.0-or-later
// Compiled with the production Phenom LCD task, LVGL, and all four real scenes.
#include "phenom_module_storage.h"
#include "phenom_sm62/clock_view.h"
#include <stdlib.h>

extern bool phenom_sm62_busy(void);
extern void phenom_sm62_reset(void);
static uint64_t wall_us;
static bool fixed_clock;
static unsigned scan_turns;
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
static unsigned input_services, serviced_window, serviced_bytes;
static bool detach_on_scan;
void protocol_keyboard_task(void);
uint32_t phenom_lcd_refresh_clock_us(void) { return wall_us; }
void keyboard_task(void) {}
void phenom_lcd_matrix_service(void) {
    assert(strips == serviced_window + 1);
    serviced_window = strips;
    ++input_services;
    wall_us += 125 + 15 + ((wire_bytes-serviced_bytes)*8000000ULL+PANEL_SPI_HZ-1)/PANEL_SPI_HZ;
    serviced_bytes = wire_bytes;
    if (detach_on_scan) phenom_lcd_select(false, t);
}
#endif

static unsigned turn(void) {
    unsigned windows = strips, bytes = wire_bytes, rows = pixel_rows;
    // One modeled input/other-mainloop opportunity before each real LCD task.
    ++scan_turns;
    if (!fixed_clock) t = wall_us / 1000;
    phenom_lcd_task(t, 100, timeout, 0, 12, "MAIN", true, true, t);
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    assert(strips-windows <= 8);
    assert(strips == serviced_window && "each transmitted window must service input");
#else
    assert(strips-windows <= 1 && pixel_rows-rows <= 8 && wire_bytes-bytes <= 971);
#endif
    // Illustrative 1 ms non-display loop and 15 us per SPI acquisition.
    // The raster sink expands packed pixel data per row; do not charge those
    // artificial calls (or the five window segments) as SPI acquisitions.
    // Host LVGL execution time is deliberately not substituted for RP2040 time.
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    // SPI time for rendered windows is charged inside each batch.
    if (strips == windows) wall_us += ((wire_bytes-bytes)*8000000ULL+PANEL_SPI_HZ-1)/PANEL_SPI_HZ;
    serviced_bytes = wire_bytes;
    wall_us += 1000;
#else
    wall_us += 1000 + (strips-windows)*15 + ((wire_bytes-bytes)*8000000ULL+PANEL_SPI_HZ-1)/PANEL_SPI_HZ;
#endif
    return pixel_rows - rows;
}

static uint32_t panel_hash(void) {
    uint32_t hash = 2166136261U;
    for (unsigned y=0;y<280;y++) for (unsigned x=0;x<480;x++)
        hash = (hash ^ raster[y][x]) * 16777619U;
    return hash;
}

static void use_settings(void) {
    phenom_lcd_set_display_settings(settings, false);  // right LCD, right USB master
}

static void paint_at(unsigned now) {
    t = now;
    turn();
    for (unsigned i=0;phenom_sm62_busy();i++) {
        assert(i<280);
        turn();
    }
}

static void measure(const char *mode, unsigned duration_ms, unsigned min_frames, unsigned max_first_rows) {
    uint64_t begin = wall_us, last = begin, max_interval = 0;
    unsigned frames = 0, rows = 0, max_rows = 0, early_rows = 0, tx_bytes = pixel_bytes, windows = strips, wire = wire_bytes;
    uint32_t hash = panel_hash();
    while (wall_us-begin < (uint64_t)duration_ms*1000) {
        rows += turn();
        if (phenom_sm62_busy() || !rows) continue;
        uint32_t next_hash = panel_hash();
        assert(next_hash != hash);
        hash = next_hash;
        uint64_t interval = wall_us-last;
        if (interval > max_interval) max_interval = interval;
        if (rows > max_rows) max_rows = rows;
        if (frames < 5 && rows > early_rows) early_rows = rows;
        last = wall_us;
        frames++;
        rows = 0;
    }
    printf("%s: %u completed frames/%llu modeled us, max interval %llu us, first-five max rows %u, max rows %u, %u windows, %u wire bytes, %u pixel bytes, last hash %08x\n",
           mode, frames, (unsigned long long)(wall_us-begin), (unsigned long long)max_interval, early_rows, max_rows, strips-windows, wire_bytes-wire, pixel_bytes-tx_bytes, hash);
    fflush(stdout);
    if (getenv("PHENOM_CADENCE_CHARACTERIZE")) return;
    assert(frames >= min_frames && "real renderer throughput fell below expected modeled cadence");
    assert(early_rows <= max_first_rows && "unchanged scan opportunities must not be spent on clean Orbit rows");
}

int main(void) {
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    protocol_keyboard_task();
#endif
    assert(phenom_lcd_set_display_settings);
    status(0,false,0,0,false,true);
    phenom_display_store_defaults(settings);
    assert(settings[5] == 2 && settings[19]);
    use_settings();
    fixed_clock = true;
    phenom_lcd_select(true, 0);
    const unsigned before_boot = scan_turns;
    paint_at(0); paint_at(10); paint_at(130); paint_at(250); paint_at(251); paint_at(252);
    assert(bl == 100);
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    assert(scan_turns-before_boot < 100 && input_services >= 140);
#endif
    assert(scan_turns - before_boot <= 146 && "full portrait frame must use bounded two-row strips");
    printf("Orbit artwork:");
    unsigned arrival_max_rows = 0;
    unsigned sparse_windows = 0, sparse_bytes = 0;
    const uint32_t loaded_orbit = panel_hash();
    for (unsigned step=0;step<90;step++) {
        unsigned rows = pixel_rows, windows = strips, bytes = wire_bytes;
        paint_at(252+50*step);
        sparse_windows += strips-windows;
        sparse_bytes += wire_bytes-bytes;
        if (step == 1) assert(panel_hash() == loaded_orbit && "SM62 publishes the already prepared load frame at first deadline");
        if (step > 0 && step <= 5 && pixel_rows-rows > arrival_max_rows) arrival_max_rows = pixel_rows-rows;
        printf(" %08x", panel_hash());
        // Force a full repaint of the same (frozen) production composition.
        // Compare every panel byte to catch stale pixels outside sparse damage.
        memcpy(expected,raster,sizeof(raster));
        phenom_sm62_reset();
        // Wake the outer LCD caller without changing visible Orbit content.
        phenom_lcd_set_clock((phenom_clock_view_t){.hours=255,.minutes=step+1});
        rows = pixel_rows;
        paint_at(t);
        assert(pixel_rows-rows == 280);
        assert(!memcmp(expected,raster,sizeof(raster)));
    }
    puts("");
    printf("Orbit (90 fixed timestamps): %u windows, %u wire bytes, tallest strip %u, arrival max %u rows/frame\n",
           sparse_windows, sparse_bytes, max_strip_rows, arrival_max_rows);
    fflush(stdout);
    if (!getenv("PHENOM_CADENCE_CHARACTERIZE")) {
        // Previous packed scheduler: 5083 windows, 2418771 bytes. Spend
        // bounded overdraw (~6%) to avoid a substantial number of turns.
        assert(sparse_windows <= 4000 && sparse_bytes <= 2570000);
    }
    // Hold the final fixed-time scene lease complete before starting modeled time.
    wall_us = (uint64_t)t*1000;
    fixed_clock = false;
    measure("Orbit (right USB/master, ship loop)", 3000, 45, 190);
    assert(getenv("PHENOM_CADENCE_CHARACTERIZE") || arrival_max_rows <= 65);
    // Detach/reacquire at a fresh clock, confirming the full-GRAM repaint path.
    settings[5] = 0;
    settings[6] = 0;
    phenom_lcd_set_clock((phenom_clock_view_t){.hours=255});
    use_settings();
    fixed_clock = true;
    unsigned restart = t+1;
    phenom_lcd_select(false, restart);
    memset(raster, 0, sizeof(raster));
    phenom_lcd_select(true, restart);
    t=restart; turn(); t=restart+10; turn(); t=restart+130; turn(); t=restart+250; turn();
    t=restart+251; turn(); paint_at(restart+252);
    assert(bl == 100);
    wall_us = (uint64_t)t*1000;
    fixed_clock = false;
    measure("Clock (right USB/master, stars on)", 2000, 38, 106);
    assert(max_strip_rows > 2 && "narrow adjacent spans must use more than two rows without increasing the byte budget");
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    detach_on_scan = true;
    unsigned windows = strips;
    phenom_lcd_set_clock((phenom_clock_view_t){.hours=12,.minutes=34});
    ++t;
    turn();
    assert(strips == windows+1 && !phenom_lcd_owned() && !bl);
#endif
    printf("PASS modeled cadence / bounded-strip input opportunities (%u turns)\n", scan_turns);
}
