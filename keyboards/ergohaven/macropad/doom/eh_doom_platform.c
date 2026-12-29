// Copyright 2026 Ergohaven
// SPDX-License-Identifier: GPL-2.0-or-later
#include "eh_doom_platform.h"

#include <setjmp.h>
#include <string.h>

#include "g_game.h"
#include "globdata.h"
#include "i_platform.h"

extern uint8_t eh_doom_indices[SCREEN_HEIGHT][SCREEN_WIDTH];
extern const uint8_t eh_doom_wad_start[];

// Keep game-owned RAM out of QMK/LVGL allocators; all game data is XIP ROM.
static uint8_t zone[48 * 1024] __attribute__((aligned(8)));
static jmp_buf guard;
static bool started, failed, finished;
static uint16_t held, tapped, posted;
static int32_t ticks;
static uint32_t frame;
static const uint8_t *palette;

void eh_doom_input(uint8_t key, bool pressed) {
    uint16_t mask = (uint16_t)1 << key;
    if (pressed) {
        held |= mask;
        tapped |= mask;
    } else {
        held &= ~mask;
    }
}

void eh_doom_clear_input(void) { held = tapped = 0; }
bool eh_doom_level_done(void) { return finished; }
uint32_t eh_doom_frame(void) { return frame; }
const uint8_t *eh_doom_pixels(void) { return &eh_doom_indices[0][0]; }
const uint8_t *eh_doom_palette(void) { return palette; }

void eh_doom_restart_level(void) {
    if (!finished || failed) return;
    eh_doom_clear_input();
    G_DeferedInitNew(sk_medium);
    finished = false;
}

bool eh_doom_tick(void) {
    if (failed) return false;
    if (finished) return true;
    if (setjmp(guard)) {
        // Never re-enter a failed engine. The mode still handles its exit key.
        failed = true;
        return false;
    }
    if (!started) {
        static const char *const argv[] = {"doom", "-nosound"};
        W_SetWad(eh_doom_wad_start);
        D_DoomInit(2, argv);
        ++ticks;
        D_DoomStep(); // Consume the engine's mandatory title tic.
        G_DeferedInitNew(sk_medium);
        started = true;
        return true;
    }
    // The engine consumes one tic, so its wait loop never waits for a QMK tick.
    ++ticks;
    D_DoomStep();
    if (_g_gameaction == ga_completed || _g_gamestate == GS_INTERMISSION) finished = true;
    return true;
}

uint8_t *I_ZoneBase(uint32_t *size) {
    *size = sizeof(zone);
    return zone;
}

int32_t I_GetTime(void) { return ticks; }

void I_StartTic(void) {
    uint16_t next = held | tapped;
    for (uint8_t key = 0; key <= KEYD_PLUS; ++key) {
        uint16_t bit = (uint16_t)1 << key;
        if ((posted ^ next) & bit) {
            event_t event = {.type = (next & bit) ? ev_keydown : ev_keyup, .data1 = key};
            D_PostEvent(&event);
        }
    }
    posted = next;
    tapped = 0;
}

void I_Log(const char *text) { (void)text; }
_Noreturn void I_Fatal(const char *message) { (void)message; longjmp(guard, 1); }
_Noreturn void I_Quit(void) { longjmp(guard, 1); }
void DMX_PlaySound(const uint8_t *data, uint8_t volume) { (void)data; (void)volume; }
void DMX_PlaySong(const uint8_t *data, boolean looping) { (void)data; (void)looping; }
void I_SetPalette(const uint8_t *p) { palette = p; }
void I_FinishUpdate(void) { ++frame; }
void I_StartWipe(void) {}
void I_FinishWipe(void) { I_FinishUpdate(); }
