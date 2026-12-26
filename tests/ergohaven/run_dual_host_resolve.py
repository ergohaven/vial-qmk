#!/usr/bin/env python3
"""Dual-host role-resolution + swap-confirm tests; source-backed, no device access.

Extracts the REAL bodies of eh_dual_host_pref_read / is_preferred /
resolve_role from keyboards/ergohaven/src/eh_dual_host.c, models the clock,
the split transport, handedness and the persisted VIA layout-options word,
then asserts the arbitration state machine:

  * the preferred-master bit selects exactly one preferred half;
  * a master/master deadlock (transport dead past the debounce) demotes the
    NON-preferred half;
  * REGRESSION: is_transport_connected() reads true at boot (connection_errors
    == 0) even inside a deadlock; resolve must not latch onto that transient
    and block demotion once the transport goes dead (an earlier link_was_up
    gate did exactly that and broke the master swap in hardware);
  * the debounce window is respected (no demote inside the window);
  * a healthy link never demotes; a slave is a no-op;
  * Mini runtime demotion needs a fresh ping to disarm the watchdog;
  * only a swap reset grants a second USB attachment attempt.

Part 2 covers the sm62 swap-confirm / failed-swap recovery (EH_SWAP_CONFIRM,
SM62_HOTPLUG_REDESIGN.md). The old EH_DUAL_HOST_HOST_GUARD boot latch is GONE
(it blocked the legit hot-plug case); in its place the demoted master waits for
confirmation from the target after applying the keymap. No confirmation within
EH_SWAP_CONFIRM_MS => roll the
pref back (with a reconcile flag) and re-take master; after the reboot the
master re-pushes the pref to the peer so both halves agree.

Run: nix-shell -p gcc python3 --run 'python3 tests/ergohaven/run_dual_host_resolve.py /tmp/eh_dh_test'
"""
from pathlib import Path
import re, subprocess, sys, json

R = Path(__file__).resolve().parents[2]
O = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/tmp/eh_dh_test")
O.mkdir(parents=True, exist_ok=True)
SRC = "keyboards/ergohaven/src/eh_dual_host.c"


def body(path, signature):
    """Extract one function body (signature ... { ... }) from a C source."""
    s = (R / path).read_text()
    hits = list(re.finditer(re.escape(signature) + r"[^;{}]*\{", s))
    assert len(hits) == 1, (path, signature, len(hits))
    a = hits[0].start()
    i = hits[0].end()
    d = 1
    while d:
        d += (s[i] == "{") - (s[i] == "}")
        i += 1
    return s[a:i] + "\n"


pre = r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>

#include "keyboards/ergohaven/phenom_mini/rev1/config.h"
#include "keyboards/ergohaven/src/eh_dual_host.h"

#define dprintln(...) ((void)0)

/* ---- modelled world state ---- */
static uint32_t now;
static bool     master      = true;
static bool     connected   = false;
static bool     left_half   = true;
static uint32_t layout_word = 0;   /* modelled VIA layout-options NVM word */
static bool     demoted     = false;

/* ---- module static that lives in eh_dual_host.c ---- */
static uint32_t resolve_start;

/* ---- stubs for QMK / platform dependencies ---- */
uint32_t timer_read32(void){ return now; }
uint32_t timer_elapsed32(uint32_t t){ return now - t; }
bool is_keyboard_master(void){ return master; }
bool is_transport_connected(void){ return connected; }
bool is_keyboard_left(void){ return left_half; }
uint32_t via_get_layout_options(void){ return layout_word; }
typedef uint8_t matrix_row_t;
static struct { bool watchdog_pinged; } shared, *const split_shmem = &shared;
static bool split_watchdog_done, reset;
static uint32_t split_watchdog_started;
#define PUT_WATCHDOG 1
static unsigned writes;
static bool drop_ping;
bool transport_write(int id, const void *data, unsigned size){
    assert(id == PUT_WATCHDOG && size == sizeof(bool));
    if (drop_ping) return false;
    shared.watchdog_pinged = *(const bool *)data;
    ++writes;
    return true;
}
void mcu_reset(void){ reset = true; }
void clear_keyboard(void){}
void wait_ms(unsigned ms){ now += ms; }
void split_role_set_master(bool value){ master = value; }
static unsigned restarts, active_attempt;
static bool reset_pending;
static uint32_t reset_pending_since;
struct { uint32_t scratch[8]; } hw;
#define watchdog_hw (&hw)
int USB_DRIVER;
static bool bus_on, locked;
static uint32_t ready_at;
void split_shared_memory_lock(void){ assert(!locked); locked = true; }
void split_shared_memory_unlock(void){ assert(locked); locked = false; }
bool usb_connected_state(void){ return bus_on && now >= ready_at && active_attempt == restarts + 1; }
void usb_disconnect(void){ bus_on = false; }
void restart_usb_driver(const int *driver){ (void)driver; assert(bus_on); wait_ms(USB_RESTART_DISCONNECT_MS); ++restarts; }
void soft_serial_target_thread_start(void){
    assert(!shared.watchdog_pinged); /* no stale ping when the receiver starts */
    demoted = true;
}
"""

split = "quantum/split_common/split_util.c"
pre += body(split, "void split_watchdog_init(")
pre += body(split, "void split_watchdog_update(")
pre += body(split, "void split_watchdog_task(")
pre += body(split, "bool split_watchdog_check(")
pre += body("quantum/split_common/transactions.c", "bool watchdog_handlers_master(")
pre += body("quantum/split_common/transactions.c", "void watchdog_handlers_slave(")
pre += body(SRC, "void eh_dual_host_become_slave(")

mini = "keyboards/ergohaven/phenom_mini/rev1/rev1.c"
pre += body(mini, "void phenom_mini_prepare_swap(")
pre += body(mini, "bool phenom_mini_wait_usb(")
pre += body(mini, "bool is_keyboard_master_impl(")
pre += body(SRC, "static void dual_host_reset_rpc(")
pre += body(SRC, "void matrix_slave_scan_user(")

prod = "".join(
    body(SRC, sig)
    for sig in (
        "uint8_t eh_dual_host_pref_read(",
        "bool eh_dual_host_is_preferred(",
        "void eh_dual_host_resolve_role(",
    )
)

main = r"""
int main(void){
    /* Model a host that only configures the target on the second attach. */
    uint8_t ack = 0;
    dual_host_reset_rpc(0, NULL, 1, &ack);
    now = 100;
    matrix_slave_scan_user();
    assert(ack == 1 && !reset && !hw.scratch[0]);
    ++now;
    matrix_slave_scan_user();
    assert(reset && hw.scratch[0] == EH_MINI_SWAP_MAGIC);
    assert(!locked);
    bus_on = true; active_attempt = 2;
    ready_at = now + 2 * SPLIT_USB_TIMEOUT + USB_RESTART_DISCONNECT_MS;
    assert(is_keyboard_master_impl() && restarts == 1 && bus_on);
    assert(!hw.scratch[0] && now == ready_at);
    ready_at = 0;
    /* A cold/ordinary boot must not inherit the retry or delay the split. */
    restarts = 0; now = 0; bus_on = true;
    assert(!is_keyboard_master_impl() && !restarts && !bus_on && now == SPLIT_USB_TIMEOUT);
    phenom_mini_prepare_swap();
    bus_on = true; active_attempt = 1; now = 0;
    assert(is_keyboard_master_impl() && !restarts && !now);
    active_attempt = 0;
    assert(!is_keyboard_master_impl() && !restarts);
    phenom_mini_prepare_swap();
    now = 0; bus_on = true;
    assert(!is_keyboard_master_impl() && restarts == 1 && !bus_on);
    assert(now + 1000 < SPLIT_WATCHDOG_TIMEOUT);
    puts("PASS Mini swap USB retry: first attach, second attach, ordinary boot, absent host");

    /* 1. The preferred bit selects exactly one preferred half. */
    layout_word = 0; /* pref = LEFT */
    left_half = true;  assert(eh_dual_host_is_preferred());
    left_half = false; assert(!eh_dual_host_is_preferred());
    layout_word = EH_DUAL_HOST_PREF_MASK; /* pref = RIGHT */
    left_half = false; assert(eh_dual_host_is_preferred());
    left_half = true;  assert(!eh_dual_host_is_preferred());

    /* 2. Deadlock: NON-preferred master demotes after the debounce. */
    layout_word = EH_DUAL_HOST_PREF_MASK; /* pref = RIGHT */
    left_half = true;                     /* left is NON-preferred */
    master = true; connected = false;
    resolve_start = 0; demoted = false; now = 1000;
    eh_dual_host_resolve_role();                 /* arm: resolve_start = 1000 */
    assert(!demoted && resolve_start == 1000);
    now = 1000 + EH_RESOLVE_DEBOUNCE_MS - 1;
    eh_dual_host_resolve_role();                 /* inside debounce */
    assert(!demoted);
    now = 1000 + EH_RESOLVE_DEBOUNCE_MS;
    eh_dual_host_resolve_role();                 /* debounce elapsed -> demote */
    assert(demoted);

    /* 3. REGRESSION (boot transient): is_transport_connected() is TRUE at boot
       (connection_errors == 0) even inside a master/master deadlock. Resolve
       must NOT latch onto that and block demotion: once the transport goes dead
       and stays dead past the debounce, the non-preferred half yields. (The old
       link_was_up gate latched on the boot transient and broke the swap.) */
    layout_word = EH_DUAL_HOST_PREF_MASK; /* pref = RIGHT */
    left_half = true;                     /* left is NON-preferred */
    master = true; connected = true;      /* boot transient: reads "connected" */
    resolve_start = 0; demoted = false; now = 0;
    eh_dual_host_resolve_role();          /* connected -> resolve_start = 0, no latch */
    assert(!demoted && resolve_start == 0);
    connected = false;                    /* errors accumulated -> deadlock is real */
    now = 1000;
    eh_dual_host_resolve_role();          /* arm: resolve_start = 1000 */
    assert(!demoted);
    now = 1000 + EH_RESOLVE_DEBOUNCE_MS;
    eh_dual_host_resolve_role();          /* debounce elapsed -> demote */
    assert(demoted);

    /* 4. PREFERRED master keeps its role in a deadlock. */
    layout_word = 0; left_half = true;    /* left preferred (pref = LEFT) */
    master = true; connected = false;
    resolve_start = 0; demoted = false; now = 1000;
    eh_dual_host_resolve_role();
    now = 1000 + EH_RESOLVE_DEBOUNCE_MS;
    eh_dual_host_resolve_role();
    assert(!demoted);

    /* 5. Healthy link: no demote, timer cleared. */
    master = true; connected = true; demoted = false;
    resolve_start = 12345; now = 999;
    eh_dual_host_resolve_role();
    assert(resolve_start == 0 && !demoted);

    /* 6. Slave: resolve is a no-op. */
    master = false; connected = false; demoted = false;
    resolve_start = 555; now = 100000;
    eh_dual_host_resolve_role();
    assert(!demoted && resolve_start == 0);

    /* The outgoing right master last sent PUT_WATCHDOG=true. The first
       slave scan must not mistake that local copy for a new peer ping. */
    for (int ping = 0; ping <= 1; ++ping) {
        left_half = false; master = true; reset = false;
        connected = true; split_watchdog_done = false;
        assert(watchdog_handlers_master(NULL, NULL));
        assert(shared.watchdog_pinged && split_watchdog_done);
        eh_dual_host_become_slave();
        assert(!master);
        watchdog_handlers_slave(NULL, NULL);
        /* The peer defers reset by 100 ms before its USB detection window. */
        now += 101 + 100 + 2 * SPLIT_USB_TIMEOUT + USB_RESTART_DISCONNECT_MS;
        split_watchdog_task();
        assert(!reset);
        now = split_watchdog_started + SPLIT_WATCHDOG_TIMEOUT;
        split_watchdog_task();
        assert(!reset);
        if (ping) shared.watchdog_pinged = true;
        watchdog_handlers_slave(NULL, NULL);
        ++now;
        split_watchdog_task();
        assert(reset == !ping && !hw.scratch[0]);
    }
    /* A short peer reboot may leave the master's link marked connected. */
    master = true; connected = true; split_watchdog_done = false;
    assert(watchdog_handlers_master(NULL, NULL));
    unsigned before = writes;
    shared.watchdog_pinged = false;
    now += 499;
    assert(watchdog_handlers_master(NULL, NULL));
    assert(writes == before);
    ++now;
    assert(watchdog_handlers_master(NULL, NULL));
    assert(writes == before + 1 && shared.watchdog_pinged);
    now += 500;
    drop_ping = true;
    assert(!watchdog_handlers_master(NULL, NULL) && !split_watchdog_done);
    drop_ping = false;
    assert(watchdog_handlers_master(NULL, NULL) && split_watchdog_done);

    puts("PASS runtime demotion requires a fresh peer watchdog ping");

    puts("PASS dual-host role resolution: pref picks one master; deadlock demotes non-preferred; boot transient does not block resolve (regression); debounce respected; healthy link + slave no-op");
    return 0;
}
"""

c = O / "dual_host_resolve.c"
c.write_text(pre + prod + main)
exe = O / "dual_host_resolve"
cmd = ["gcc", "-I", str(R), "-std=gnu11", "-Wall", "-Wextra", "-Werror",
       "-Wno-unused-parameter", "-fsanitize=undefined", str(c), "-o", str(exe)]
p = subprocess.run(cmd, capture_output=True, text=True)
(O / "build.log").write_text(p.stdout + p.stderr)
assert p.returncode == 0, p.stderr

p = subprocess.run([str(exe)], capture_output=True, text=True, timeout=5)
(O / "result.log").write_text(p.stdout + p.stderr)
print(p.stdout + p.stderr)
resolve_ok = (p.returncode == 0)

# ---- Part 2: sm62 swap-confirm / rollback / reconcile (EH_SWAP_CONFIRM) ----
# The old EH_DUAL_HOST_HOST_GUARD (boot-latch swap guard) is GONE: it blocked the
# legit hot-plug case ("boot with one PC, hot-plug a second into the target half,
# then swap"). In its place the demoted master waits for proof that the target
# applied the complete keymap. Rollback remains armed through chunk transfer,
# validation and flash writes; the host model injects failures at those seams.
confirm_pre = r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include <stddef.h>
#include <string.h>

/* Constants mirrored from eh_dual_host.c / sm62 config.h */
#define EH_SM62_PREF_MARKER           0xE6D6u
#define EH_SM62_PREF_VERSION          1u
#define EH_DUAL_HOST_PREF_LEFT        0u
#define EH_DUAL_HOST_PREF_RIGHT       1u
#define KB_SETTINGS_LED_COLORS_OFFSET 0u
#define KB_SETTINGS_LED_COLORS_SIZE   64u
#define EH_SWAP_CONFIRM_MS            9000u
#define EH_SWAP_PULL_MS               2000u
#define EH_SWAP_CONFIRM
#define EH_DUAL_HOST_KEYMAP_PULL
#define EH_KEYMAP_HDR_LEN              6
#define EH_KEYMAP_CHUNK                2
#define EH_PULL_IMAGE_SIZE             4
#define EH_PULL_APPLIED                0xA5u
#define EH_PULL_BUDGET                 4
#define EH_PULL_MAX_RETRY              3
#define RPC_DUAL_HOST_KEYMAP_PULL      91
#define EH_DUAL_HOST_CONFIG_RPC       90 /* arbitrary RPC id for the model */
#define dprintln(...)                 ((void)0)

/* eh_pref_record_t -- must match eh_dual_host.c byte-for-byte (layout feeds crc) */
typedef struct __attribute__((packed)) {
    uint16_t marker;
    uint8_t  version;
    uint8_t  pref;
    uint8_t  keymap_sync_needed;
    uint8_t  reserved[2];
    uint16_t crc;
} eh_pref_record_t;

static uint16_t eh_pref_crc16(const void *data, uint8_t size); /* defined in prod */

/* ---- modelled world state ---- */
static uint32_t now;
static bool     kbd_master   = true;
static bool     transport_up = true;
static bool     reset_called = false;
static uint8_t  rpc_ack      = 1;        /* peer ack transaction_rpc_exec writes back */
static uint8_t  pushed_pref  = 0xEE;     /* pref handed to the last transaction_rpc_exec */
static int      rpc_calls    = 0;
static uint8_t  flash[KB_SETTINGS_LED_COLORS_SIZE]; /* modelled NVM block */

/* module statics from eh_dual_host.c under EH_SWAP_CONFIRM */
static bool          eh_swap_confirm_recv;
static bool          eh_confirm_expired;
static bool          reset_pending;
static uint32_t      reset_pending_since;
static uint8_t       eh_cfg_staged_pref;
static bool          eh_cfg_staged_pull, eh_cfg_staged, eh_cfg_applied;
static uint32_t      eh_cfg_generation;
static bool          admit = true, persist_ok = true, image_ok = true;
static bool          bad_chunk;
static bool          demoted;
static unsigned      images_written, reports_sent;
static uint8_t       eh_pull_image[EH_PULL_IMAGE_SIZE], eh_pull_resp[EH_KEYMAP_CHUNK + 2];
static bool          eh_pull_active, eh_pull_checked, eh_pull_wanted, eh_pull_aborted, eh_pull_committed;
static uint32_t      eh_pull_next, eh_pull_end, eh_pull_started;
static uint8_t       eh_pull_retry;
static void dual_host_keymap_pull_rpc(uint8_t, const void *, uint8_t, void *);
static bool          eh_awaiting_confirm;
static uint32_t      eh_confirm_start;
static uint8_t       eh_swap_old_pref;

/* ---- stubs for QMK / platform / flash dependencies ---- */
uint32_t timer_read32(void){ return now; }
uint32_t timer_elapsed32(uint32_t t){ return now - t; }
bool is_keyboard_master(void){ return kbd_master; }
bool is_transport_connected(void){ return transport_up; }
void mcu_reset(void){ reset_called = true; }
bool sm62_flash_begin(void){ return admit; }
bool sm62_flash_end(void){ return persist_ok && image_ok; }
void split_shared_memory_lock(void){}
void split_shared_memory_unlock(void){}
void wait_ms(uint32_t delay){ now += delay; }
static void eh_dual_host_become_slave(void){ demoted = true; kbd_master = false; }
uint32_t nvm_dynamic_keymap_transfer_start(void){ return 0; }
uint32_t nvm_dynamic_keymap_transfer_end(void){ return EH_PULL_IMAGE_SIZE - 1; }
void nvm_dynamic_keymap_read_buffer(uint32_t off, uint32_t size, uint8_t *dst){
    for (uint32_t i = 0; i < size; i++) dst[i] = off + i + 0x11;
}
void nvm_dynamic_keymap_update_buffer(uint32_t off, uint32_t size, uint8_t *data){
    assert(off == 0 && size == EH_PULL_IMAGE_SIZE);
    for (uint32_t i = 0; i < size; i++) assert(data[i] == 0x11 + i);
    images_written++;
}
void eeconfig_read_kb_datablock(void *dst, uint32_t off, uint32_t size){
    for (uint32_t i = 0; i < size; i++) ((uint8_t*)dst)[i] = flash[off + i];
}
void eeconfig_update_kb_datablock(const void *src, uint32_t off, uint32_t size){
    if (persist_ok) memcpy(flash + off, src, size);
}
bool transaction_rpc_exec(int8_t id, uint8_t i2s, const void *i2s_buf, uint8_t t2i, void *t2i_buf){
    if (id == RPC_DUAL_HOST_KEYMAP_PULL) {
        dual_host_keymap_pull_rpc(i2s, i2s_buf, t2i, t2i_buf);
        if (i2s == 1) reports_sent++;
        if (bad_chunk && i2s != 1) ((uint8_t *)t2i_buf)[0] ^= 0x10;
        return true;
    }
    rpc_calls++;
    pushed_pref = (i2s_buf && i2s >= 1) ? ((const uint8_t*)i2s_buf)[0] : 0xEE;
    if (t2i_buf && t2i >= 1) ((uint8_t*)t2i_buf)[0] = rpc_ack;
    return true; /* transport delivered; rpc_ack carries the peer's verdict */
}
/* generic pref read (EH_DUAL_HOST_PREF_SM62 branch) -- reads the modelled record */
static uint8_t eh_dual_host_pref_read(void){
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    if (rec.marker != EH_SM62_PREF_MARKER || rec.version != EH_SM62_PREF_VERSION) return EH_DUAL_HOST_PREF_LEFT;
    if (rec.crc != eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))) return EH_DUAL_HOST_PREF_LEFT;
    return rec.pref == EH_DUAL_HOST_PREF_RIGHT ? EH_DUAL_HOST_PREF_RIGHT : EH_DUAL_HOST_PREF_LEFT;
}
"""

confirm_prod = "".join(
    body(SRC, sig)
    for sig in (
        "static uint16_t eh_pref_crc16(",
        "static bool eh_dual_host_pref_store_sm62(",
        "static bool eh_dual_host_pref_write_sm62(",
        "static uint8_t eh_dual_host_pref_read_ksn_sm62(",
        "static bool eh_dual_host_pref_clear_ksn_sm62(",
        "static bool eh_dual_host_pref_write_rollback_sm62(",
        "static uint8_t eh_dual_host_pref_read_reconcile_sm62(",
        "static bool eh_dual_host_pref_clear_reconcile_sm62(",
        "static bool eh_dual_host_sync_pref(",
        "static void dual_host_config_rpc(",
        "static void eh_dual_host_cfg_apply_staged(",
        "static void dual_host_reset_rpc(",
        "static void dual_host_keymap_pull_rpc(",
        "static bool eh_dual_host_apply_keymap(",
        "static void eh_dual_host_pull_task(",
        "static void eh_dual_host_confirm_task(",
        "static void eh_dual_host_reconcile_task(",
    )
)

confirm_main = r"""
/* Write a valid pref record into the modelled flash. */
static void set_record(uint8_t pref, uint8_t ksn, uint8_t reconcile){
    eh_pref_record_t rec;
    rec.marker = EH_SM62_PREF_MARKER; rec.version = EH_SM62_PREF_VERSION;
    rec.pref = pref; rec.keymap_sync_needed = ksn;
    rec.reserved[0] = reconcile; rec.reserved[1] = 0;
    rec.crc = eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc));
    eeconfig_update_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
}
static eh_pref_record_t read_record(void){
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    return rec;
}

int main(void){
    /* ---- confirm task ---- */
    /* D1: not awaiting -> no-op. */
    reset_called = false; eh_awaiting_confirm = false; eh_swap_confirm_recv = false; now = 0;
    eh_dual_host_confirm_task();
    assert(!reset_called && !eh_awaiting_confirm);

    /* Staging never authorizes reset, even if a previous write succeeded. */
    uint8_t stage[] = {EH_DUAL_HOST_PREF_RIGHT, 1}, ack = 0;
    dual_host_config_rpc(sizeof(stage), stage, 1, &ack);
    assert(ack == 1);
    dual_host_config_rpc(1, stage, 1, &ack);
    assert(ack == 0);
    admit = false;
    eh_dual_host_cfg_apply_staged();
    dual_host_reset_rpc(0, NULL, 1, &ack);
    assert(!reset_pending && ack == 0);
    admit = true; persist_ok = false;
    dual_host_config_rpc(sizeof(stage), stage, 1, &ack);
    eh_dual_host_cfg_apply_staged();
    dual_host_config_rpc(1, stage, 1, &ack);
    assert(ack == 0);
    dual_host_reset_rpc(0, NULL, 1, &ack);
    assert(!reset_pending && ack == 0);
    persist_ok = true;
    dual_host_config_rpc(sizeof(stage), stage, 1, &ack);
    eh_dual_host_cfg_apply_staged();
    dual_host_config_rpc(1, stage, 1, &ack);
    assert(ack == 1);
    dual_host_reset_rpc(0, NULL, 1, &ack);
    assert(reset_pending && ack == 1);
    reset_pending = false;

    /* A valid chunk and even a full download are not proof of persistence. */
    eh_awaiting_confirm = true; eh_confirm_start = 0; now = 100;
    image_ok = false;
    eh_dual_host_pull_task();
    assert(images_written == 1 && reports_sent == 0 && !eh_swap_confirm_recv);
    assert(eh_dual_host_pref_read_ksn_sm62() == 1);
    eh_dual_host_confirm_task();
    assert(eh_awaiting_confirm && !reset_called);
    image_ok = true;
    eh_dual_host_pull_task();
    assert(images_written == 2 && reports_sent == 0 && eh_dual_host_pref_read_ksn_sm62() == 0);
    eh_dual_host_pull_task();
    assert(images_written == 2 && reports_sent == 1 && eh_swap_confirm_recv);
    eh_dual_host_confirm_task();
    assert(!eh_awaiting_confirm && !eh_swap_confirm_recv && !reset_called);

    /* D3: awaiting, deadline NOT reached -> keep waiting. */
    eh_awaiting_confirm = true; eh_swap_confirm_recv = false; eh_confirm_start = 1000;
    now = 1000 + EH_SWAP_CONFIRM_MS - 1;
    eh_dual_host_confirm_task();
    assert(eh_awaiting_confirm && !reset_called);

    /* D4: awaiting, deadline reached, no proof -> rollback: pref=old, ksn=0,
     *     reconcile=1 written to flash, then mcu_reset. */
    set_record(EH_DUAL_HOST_PREF_RIGHT, 1, 0); /* pre-swap state: pref=RIGHT, ksn=1 */
    eh_swap_old_pref = EH_DUAL_HOST_PREF_LEFT;  /* the pref to restore */
    eh_awaiting_confirm = true; eh_swap_confirm_recv = false; eh_confirm_start = 1000;
    now = 1000 + EH_SWAP_CONFIRM_MS + 1; reset_called = false;
    admit = false;
    eh_dual_host_confirm_task();
    assert(!reset_called && eh_awaiting_confirm); /* retain rollback until durable */
    const uint8_t applied = EH_PULL_APPLIED;
    dual_host_keymap_pull_rpc(1, &applied, 1, &ack);
    assert(!eh_swap_confirm_recv && ack == 0); /* late report cannot cancel rollback */
    admit = true;
    eh_dual_host_confirm_task();
    assert(reset_called);                          /* rolled back + rebooted */
    assert(!eh_awaiting_confirm);
    eh_pref_record_t rec = read_record();
    assert(rec.pref == EH_DUAL_HOST_PREF_LEFT);    /* old pref restored */
    assert(rec.keymap_sync_needed == 0);           /* keymap current, no pull */
    assert(rec.reserved[0] == 1);                  /* reconcile flag raised */
    assert(rec.crc == eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))); /* valid crc */
    assert(eh_dual_host_pref_read_reconcile_sm62() == 1);

    /* ---- reconcile task (one coherent flow; its local statics latch once) ---- */
    /* Fresh record carrying the reconcile flag: this half re-took master after
     * the rollback reboot; the peer still holds the failed swap's pref. */
    set_record(EH_DUAL_HOST_PREF_LEFT, 0, 1); /* pref=LEFT (old), reconcile=1 */
    now = 100; kbd_master = false; transport_up = false; rpc_calls = 0; rpc_ack = 1;
    /* R1: not master yet -> no push. */
    eh_dual_host_reconcile_task();
    assert(rpc_calls == 0);
    /* R2: master but transport down -> no push. */
    kbd_master = true; transport_up = false; now = 200;
    eh_dual_host_reconcile_task();
    assert(rpc_calls == 0);
    /* R3: transport up but inside the 500 ms retry throttle -> no push. */
    transport_up = true; now = 300;
    eh_dual_host_reconcile_task();
    assert(rpc_calls == 0);
    /* R4: past the throttle, peer acks -> push pref, clear the reconcile flag. */
    now = 1600;
    eh_dual_host_reconcile_task();
    assert(rpc_calls == 2);
    assert(pushed_pref == EH_DUAL_HOST_PREF_LEFT);        /* re-pushed the restored pref */
    assert(eh_dual_host_pref_read_reconcile_sm62() == 0); /* flag cleared */
    rec = read_record();
    assert(rec.pref == EH_DUAL_HOST_PREF_LEFT && rec.keymap_sync_needed == 0); /* preserved */
    /* R5: done -> no further pushes. */
    now = 5000;
    eh_dual_host_reconcile_task();
    assert(rpc_calls == 2);

    /* A live target with broken transfer must yield, not remain a second master. */
    eh_pull_active = eh_pull_checked = eh_pull_aborted = eh_pull_committed = false;
    set_record(EH_DUAL_HOST_PREF_RIGHT, 1, 0);
    bad_chunk = true;
    eh_dual_host_pull_task();
    assert(eh_pull_wanted && images_written == 2 && reports_sent == 1);
    now += EH_SWAP_PULL_MS;
    eh_dual_host_pull_task();
    assert(demoted && eh_pull_aborted && eh_dual_host_pref_read_ksn_sm62() == 1);

    puts("PASS dual-host swap confirm/rollback/reconcile: proof cancels rollback; deadline rolls pref back (old, ksn=0, reconcile=1) + reset; reconcile re-pushes pref to peer and clears the flag once acked; master/transport/throttle gates hold");
    return 0;
}
"""

cc = O / "dual_host_confirm.c"
cc.write_text(confirm_pre + confirm_prod + confirm_main)
cexe = O / "dual_host_confirm"
ccmd = ["gcc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
        "-Wno-unused-parameter", "-fsanitize=undefined", str(cc), "-o", str(cexe)]
cp = subprocess.run(ccmd, capture_output=True, text=True)
(O / "confirm_build.log").write_text(cp.stdout + cp.stderr)
assert cp.returncode == 0, cp.stderr

cp = subprocess.run([str(cexe)], capture_output=True, text=True, timeout=5)
(O / "confirm_result.log").write_text(cp.stdout + cp.stderr)
print(cp.stdout + cp.stderr)
confirm_ok = (cp.returncode == 0)

# ---- Part 3: dispatch wiring contract (regression guard for the review #2 blocker) ----
# Review #2 caught a blocker the unit tests above could NOT see: confirm_task
# lived in eh_dual_host_task(), which matrix_post_scan dispatches ONLY on the
# master (via matrix_scan_kb). A half demoted for a swap is a SLAVE, so it never
# ran eh_dual_host_task again -- the whole confirm/rollback was dead code on the
# one half that needs it (bad swap fell back to the raw 10s watchdog + silent
# keymap clobber). matrix_post_scan routes slaves to matrix_slave_scan_kb ->
# matrix_slave_scan_user. These source-level assertions pin the wiring so a
# future dispatch refactor cannot silently re-kill the rollback.
slave_hook  = body(SRC, "void matrix_slave_scan_user(")
# Match the CALL (with `();`), not just the identifier, so a comment mentioning
# the function cannot produce a false pass (critic re-check 🟡).
wiring_slave  = "eh_dual_host_confirm_task();"  in slave_hook
master_task = body(SRC, "void eh_dual_host_task(")
# reconcile is master logic (runs on the re-taken master) -> stays in the task.
wiring_master = "eh_dual_host_reconcile_task();" in master_task
wiring_ok = wiring_slave and wiring_master
if wiring_ok:
    print("PASS dual-host dispatch wiring: confirm task reachable from the slave hook "
          "(matrix_slave_scan_user); reconcile stays in the master task")
else:
    print(f"FAIL dual-host dispatch wiring: slave_hook_calls_confirm={wiring_slave} "
          f"master_task_calls_reconcile={wiring_master}")

(O / "result.json").write_text(json.dumps({
    "compile_exit": 0,
    "test_exit": 0 if (resolve_ok and confirm_ok and wiring_ok) else 1,
    "resolve_test_exit": 0 if resolve_ok else 1,
    "confirm_test_exit": 0 if confirm_ok else 1,
    "wiring_ok": wiring_ok,
    "source": "actual production eh_dual_host resolve/pref + swap-confirm/rollback/reconcile bodies; world + sm62 flash modelled; dispatch wiring asserted from source",
}, indent=2))
raise SystemExit(0 if (resolve_ok and confirm_ok and wiring_ok) else 1)