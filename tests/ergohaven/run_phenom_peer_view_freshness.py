#!/usr/bin/env python3
"""Exercise the Phenom display mailbox reader against a simulated concurrent RPC."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCENE = ROOT / 'keyboards/ergohaven/src'

PREAMBLE = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define PHENOM_LCD_SM62_MODES
#define KC_NO 0

typedef struct { uint8_t layer; } phenom_lcd_view_t;
typedef struct { int value; } phenom_media_t;
typedef struct { bool active; } brightness_preview_t;
static bool sent_view_valid, peer_view_valid, peer_media_valid, locked, publish_on_lock;
static unsigned media_rx_parts;
static uint32_t clock_now, peer_view_received, peer_media_received;
static brightness_preview_t peer_preview;
static phenom_lcd_view_t peer_view;
static uint8_t peer_view_bytes;
static phenom_media_t peer_media;
static bool render_valid;

static void publish(void) {
    assert(locked);
    peer_view_received = peer_media_received = clock_now;
    peer_view_valid = peer_media_valid = true;
    peer_view.layer = 2;
    peer_view_bytes = sizeof(peer_view);
    peer_media.value = 42;
}
static void split_shared_memory_lock(void) {
    assert(!locked);
    locked = true;
    if (publish_on_lock) {
        publish_on_lock = false;
        ++clock_now;  // RPC ran after housekeeping sampled its clock, before the lock was acquired.
        publish();
    }
}
static void split_shared_memory_unlock(void) { assert(locked); locked = false; }
static uint32_t timer_read32(void) { return clock_now; }
static bool preview_live(const brightness_preview_t *p, uint32_t t) { (void)t; return p->active; }
static bool phenom_sm62_valid(void) { return render_valid; }
static uint16_t phenom_sm62_keycode(uint8_t l, uint8_t r, uint8_t c) { return 4 + l + r + c; }
'''

TEST = r'''
static void check_reads(void) {
    int media;
    clock_now = 1000;
    publish_on_lock = true;
    assert(render(false, true, &media) == 8 && "a newly received view must keep key labels visible");
    assert(media == 42);
    clock_now = 3001;
    assert(render(false, true, &media) == 8 && media == 42);
    clock_now = 3002;
    assert(render(false, true, &media) == KC_NO && media == 0);

    clock_now = UINT32_MAX;
    publish_on_lock = true; // Same interleaving across timer wrap.
    assert(render(false, true, &media) == 8 && media == 42);
    clock_now = 1;
    assert(render(false, true, &media) == 8 && media == 42);
    sent_view_valid = true;
    assert(render(false, false, &media) == KC_NO && media == 0);
    assert(!peer_view_valid && !peer_media_valid && !sent_view_valid);
    assert(render(false, true, &media) == KC_NO && media == 0);
    assert(render(true, false, &media) == 4 + 0 + 1 + 1 && media == 0);
}
int main(void) {
    check_reads();
    puts("PASS Phenom LCD: labels and media survive a new RPC at lock acquisition; real expiry, timer wrap and link-loss controls pass");
}
'''


def main():
    runtime = (SCENE / 'phenom_lcd_runtime.c').read_text()
    layout = (SCENE / 'phenom_sm62/layout.c').read_text()
    task = runtime[runtime.index('void phenom_lcd_runtime_task(void)'):]
    start = task.index('    split_shared_memory_lock();\n')
    end = task.index('    split_shared_memory_unlock();\n', start) + len('    split_shared_memory_unlock();\n')
    labels = next(line for line in layout.splitlines() if 'phenom_sm62_valid() ? phenom_sm62_keycode(' in line)
    render = r'''
static uint16_t render(bool master, bool connected, int *media_value) {
    uint32_t now = timer_read32();  // Some releases also use task-start time for the mailbox.
    (void)now;
    phenom_lcd_view_t view = {0};
    uint8_t view_bytes = sizeof(view);
    phenom_media_t media = {0};
    bool valid = master;
    brightness_preview_t preview = {0};
''' + task[start:end] + r'''
    (void)preview;
    *media_value = media.value;
    render_valid = valid;
    const uint8_t layer = view.layer, r = 1, c = 1;
''' + labels + '\n    return keycode;\n}\n'
    with tempfile.TemporaryDirectory(prefix='phenom-peer-view-') as directory:
        exe = Path(directory) / 'probe'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-x', 'c', '-', '-o', str(exe)],
                       input=PREAMBLE + render + TEST, text=True, check=True)
        return subprocess.run([str(exe)], timeout=5).returncode


if __name__ == '__main__':
    raise SystemExit(main())
