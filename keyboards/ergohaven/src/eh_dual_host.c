// Copyright 2026 Ergohaven contributors
// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Dual-host arbitration and master-swap for wired split Ergohaven keyboards.
 * See src/eh_dual_host.h for the design overview.
 */

#include "eh_dual_host.h"

#ifdef EH_DUAL_HOST_ENABLE

#include QMK_KEYBOARD_H

#include <stddef.h>

#ifdef EH_DUAL_HOST_KEYMAP_PULL
#    include "synchronization_util.h"
#endif

#include "action.h"     // clear_keyboard
#include "bootloader.h" // mcu_reset
#include "debug.h"
#include "eh_split_sync.h"
#include "ergohaven_rgb.h" // layer_state_set_rgb
#include "nvm_dynamic_keymap.h"
#include "quantum/split_common/split_util.h"
#include "quantum/split_common/transactions.h"
#include "quantum/split_common/transport.h" // RPC_M2S_BUFFER_SIZE
#include "serial.h"     // soft_serial_target_thread_start
#include "timer.h"
#include "usb_util.h"   // usb_disconnect
#include "via.h"        // via_get_layout_options / via_set_layout_options
#include "wait.h"

// soft_serial_target_thread_start() (declared in serial.h) starts the slave
// responder thread without re-running serial_transport_driver_slave_init():
// on RP2040 in full-duplex the vendor PIO driver programs the identical state
// machines for master and slave (both call pio_init(tx, rx)), so the hardware
// is already in the target role's state for a runtime role switch.

#define EH_KEYMAP_HDR_LEN 6 // offset(4) + len(2)
// transaction_rpc_exec() takes a uint8_t size, so the wire payload caps at 255.
#define EH_KEYMAP_CHUNK (255 - EH_KEYMAP_HDR_LEN)
#ifdef EH_SWAP_CONFIRM
// The pull RPC also accepts a one-byte completion report (a chunk request
// always has a six-byte header). Its reply acknowledges receipt, not a write.
#    define EH_PULL_APPLIED 0xA5u
#endif

static bool     swap_pending;
static bool     reset_pending;
static uint32_t reset_pending_since;

// Role-resolution state: timestamp when this master first saw the transport
// dead (0 = transport healthy, or we are not master). See eh_dual_host_task().
static uint32_t resolve_start;
#ifdef EH_DUAL_HOST_REQUIRE_PEER
#    define EH_DUAL_HOST_ANNOUNCE_INTERVAL_MS 200u
static uint32_t last_announcement;
#endif

#ifdef EH_SWAP_CONFIRM
// Swap confirmation + failed-swap recovery (SM62_HOTPLUG_REDESIGN.md §4.2-4.3).
// Replaces the old EH_DUAL_HOST_HOST_GUARD boot latch, which blocked the legit
// "booted with one PC, hot-plug a second into the target half" case. Now the
// demoted master waits for an explicit completion message from the new master.
// A read request is not proof: the transfer or flash write can still fail.
static bool          eh_swap_confirm_recv; // protected by the split mutex
static bool          eh_confirm_expired;   // reject late reports after rollback starts
static bool          eh_awaiting_confirm;  // demoted master awaits the proof
static uint32_t      eh_confirm_start;     // deadline anchor (timer_read32)
static uint8_t       eh_swap_old_pref;     // pref to restore if the swap fails
#endif

#ifdef EH_DUAL_HOST_PREF_SM62
/*
 * sm62 preference backend.
 *
 * sm62 keeps VIA_EEPROM_LAYOUT_OPTIONS_SIZE at 1 — widening it to reach a spare
 * pref bit would shift the legacy EEPROM layout — so the preference cannot live
 * in the VIA layout-options word. It is persisted instead in the
 * KB_SETTINGS_LED_COLORS block, which sm62 leaves unused (RGBLIGHT_ENABLE and
 * RGB_MATRIX_ENABLE are both off, enforced by an #error guard in sm62/config.h).
 * The block keeps its declared size, so no later EEPROM offset moves. The keymap
 * itself is PULLED by the new master (EH_DUAL_HOST_KEYMAP_PULL) because sm62's
 * flash_guard forbids NVM writes from the RPC worker. See
 * SM62_DUAL_HOST_DESIGN.md sections 1.1-1.3 and 2.
 */
#include <eeconfig.h>
#include "keyboards/ergohaven/sm62/flash_guard.h" // sm62_flash_begin / sm62_flash_end

#define EH_SM62_PREF_MARKER  0xE6D6u
#define EH_SM62_PREF_VERSION 1u

typedef struct __attribute__((packed)) {
    uint16_t marker;             // EH_SM62_PREF_MARKER
    uint8_t  version;            // EH_SM62_PREF_VERSION
    uint8_t  pref;               // EH_DUAL_HOST_PREF_LEFT / _RIGHT
    uint8_t  keymap_sync_needed; // 1 = the new master must pull the keymap
    uint8_t  reserved[2];
    uint16_t crc;                // CRC16-CCITT over the bytes preceding this field
} eh_pref_record_t;

STATIC_ASSERT(sizeof(eh_pref_record_t) <= KB_SETTINGS_LED_COLORS_SIZE,
              "eh_pref_record_t must fit the KB_SETTINGS_LED_COLORS block");

// CRC16-CCITT-FALSE (poly 0x1021, init 0xFFFF); mirrors app_layout_crc16_byte (hid.c).
static uint16_t eh_pref_crc16(const void *data, uint8_t size) {
    const uint8_t *p = data;
    uint16_t crc = 0xFFFF;
    while (size--) {
        crc ^= (uint16_t)(*p++) << 8;
        for (uint8_t bit = 0; bit < 8; bit++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static uint8_t eh_dual_host_pref_read_sm62(void) {
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    if (rec.marker != EH_SM62_PREF_MARKER || rec.version != EH_SM62_PREF_VERSION) {
        return EH_DUAL_HOST_PREF_LEFT; // blank/corrupt record -> factory default
    }
    if (rec.crc != eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))) {
        return EH_DUAL_HOST_PREF_LEFT;
    }
    return rec.pref == EH_DUAL_HOST_PREF_RIGHT ? EH_DUAL_HOST_PREF_RIGHT : EH_DUAL_HOST_PREF_LEFT;
}

static bool eh_dual_host_pref_store_sm62(eh_pref_record_t *rec) {
    rec->crc = eh_pref_crc16(rec, offsetof(eh_pref_record_t, crc));
    if (!sm62_flash_begin()) return false;
    eeconfig_update_kb_datablock(rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(*rec));
    return sm62_flash_end();
}

static bool eh_dual_host_pref_write_sm62(uint8_t pref, bool pull_needed) {
    eh_pref_record_t rec = {
        .marker = EH_SM62_PREF_MARKER,
        .version = EH_SM62_PREF_VERSION,
        .pref = pref,
        .keymap_sync_needed = pull_needed,
    };
    return eh_dual_host_pref_store_sm62(&rec);
}

// Read the record's keymap_sync_needed flag without touching pref. A blank or
// CRC-bad record reports 0 (no pull needed) -- the same fail-safe as pref_read.
static uint8_t eh_dual_host_pref_read_ksn_sm62(void) {
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    if (rec.marker != EH_SM62_PREF_MARKER || rec.version != EH_SM62_PREF_VERSION) return 0;
    if (rec.crc != eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))) return 0;
    return rec.keymap_sync_needed ? 1 : 0;
}

// Clear keymap_sync_needed after a successful pull, preserving pref/marker/version.
// Main-loop only (takes flash admission), same contract as pref_write_sm62.
static bool eh_dual_host_pref_clear_ksn_sm62(void) {
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    if (rec.marker != EH_SM62_PREF_MARKER || rec.version != EH_SM62_PREF_VERSION) return false;
    if (rec.crc != eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))) return false;
    rec.keymap_sync_needed = 0;
    return eh_dual_host_pref_store_sm62(&rec);
}

// Rollback write for a failed swap (SM62_HOTPLUG_REDESIGN.md §4.3): restore the
// old pref with ksn=0 (this half's keymap is current -- it was the old master and
// the sm62 pull never touched it) and raise reserved[0] as a reconcile flag so the
// post-reboot master re-pushes the pref to the peer. A local-only rollback would
// leave the peer holding the failed swap's pref -> a both-preferred deadlock that
// resolve_role cannot break (critic B3).
static bool eh_dual_host_pref_write_rollback_sm62(uint8_t pref) {
    eh_pref_record_t rec = {
        .marker = EH_SM62_PREF_MARKER,
        .version = EH_SM62_PREF_VERSION,
        .pref = pref,
        .reserved = {1, 0}, // peer may still hold the failed swap's preference
    };
    return eh_dual_host_pref_store_sm62(&rec);
}

// Read the reconcile flag (reserved[0]) without touching pref. Blank/CRC-bad -> 0.
static uint8_t eh_dual_host_pref_read_reconcile_sm62(void) {
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    if (rec.marker != EH_SM62_PREF_MARKER || rec.version != EH_SM62_PREF_VERSION) return 0;
    if (rec.crc != eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))) return 0;
    return rec.reserved[0] ? 1 : 0;
}

// Clear the reconcile flag once the peer acked the pref re-push, preserving
// pref/ksn. Main-loop only (takes flash admission), same contract as clear_ksn.
static bool eh_dual_host_pref_clear_reconcile_sm62(void) {
    eh_pref_record_t rec;
    eeconfig_read_kb_datablock(&rec, KB_SETTINGS_LED_COLORS_OFFSET, sizeof(rec));
    if (rec.marker != EH_SM62_PREF_MARKER || rec.version != EH_SM62_PREF_VERSION) return false;
    if (rec.crc != eh_pref_crc16(&rec, offsetof(eh_pref_record_t, crc))) return false;
    rec.reserved[0] = 0;
    return eh_dual_host_pref_store_sm62(&rec);
}
#endif // EH_DUAL_HOST_PREF_SM62

static uint8_t eh_dual_host_pref_read(void) {
#ifdef EH_DUAL_HOST_PREF_SM62
    return eh_dual_host_pref_read_sm62();
#else
    return (via_get_layout_options() & EH_DUAL_HOST_PREF_MASK) ? EH_DUAL_HOST_PREF_RIGHT : EH_DUAL_HOST_PREF_LEFT;
#endif
}

#ifndef EH_DUAL_HOST_PREF_SM62
static void eh_dual_host_pref_write(uint8_t pref) {
    uint32_t raw = via_get_layout_options();
    raw &= ~EH_DUAL_HOST_PREF_MASK;
    if (pref == EH_DUAL_HOST_PREF_RIGHT) {
        raw |= EH_DUAL_HOST_PREF_MASK;
    }
    via_set_layout_options(raw);
}
#endif

static void eh_dual_host_become_slave(void) {
    dprintln("EH dual-host: yielding master role (not the preferred side)");
    // Release everything towards our own host before giving up the role.
    clear_keyboard();
    wait_ms(20); // let the empty report reach the host
    split_role_set_master(false);
#if defined(SPLIT_WATCHDOG_ENABLE)
    // We were master, so split_watchdog_started was never armed (split_post_init
    // only inits it for a boot-time slave). Re-arm with a fresh window, else
    // timer_elapsed32(0) == uptime trips the watchdog and resets us in a loop.
    // The surviving master's PUT_WATCHDOG ping clears `done` shortly after.
    split_watchdog_init();
    split_watchdog_update(false);
#ifdef EH_SWAP_CONFIRM
    // Also clear the stale master-phase ping buffer (critic B1): the master phase
    // leaves split_shmem->watchdog_pinged == true and the slave watchdog handler
    // re-latches it every scan, so without this the 10 s backstop watchdog would
    // read "master alive" forever. sm62 swap-confirm only -- phenom/phenom_mini
    // keep the old behavior and stay byte-identical. The swap-confirm signal is
    // the keymap completion report, not this flag; this only keeps the backstop honest.
    split_shmem->watchdog_pinged = false;
#endif
#endif
    // The yielding half stays powered; it just stops enumerating, exactly like
    // the classic QMK slave. A later promotion would reconnect the bus.
    usb_disconnect();
    soft_serial_target_thread_start();
}

/**
 * Is this half the side that the persisted preference names as master?
 * Compares the shared VIA layout-options bit (synced master<->slave over
 * RPC_PHENOM_CONFIG) against local handedness (SPLIT_HAND_PIN / GP29).
 */
static bool eh_dual_host_is_preferred(void) {
    return (eh_dual_host_pref_read() == EH_DUAL_HOST_PREF_LEFT) == is_keyboard_left();
}

/**
 * Deterministic master/master deadlock resolution.
 *
 * When both halves boot into live hosts they both come up as master and the
 * split link dead-locks: neither initiator gets a normal target reply. The
 * persisted preference breaks the tie once the debounce expires. Full-duplex
 * boards with the peer guard also require an announcement from the preferred
 * initiator; a failed connection by itself is not evidence of a second master.
 */
static void eh_dual_host_resolve_role(void) {
    if (!is_keyboard_master()) {
        resolve_start = 0;
        return;
    }
    if (is_transport_connected()) {
        // Link healthy — or still in the boot transient, where connection_errors
        // has not reached SPLIT_MAX_CONNECTION_ERRORS yet so is_transport_connected()
        // reads true even in a master/master deadlock. Either way: not a deadlock
        // we can act on right now. Do NOT latch any "link was up" state here — at
        // boot it is already true, and gating demotion on it blocks resolution.
        resolve_start = 0;
        return;
    }
    if (resolve_start == 0) {
        resolve_start = timer_read32();
#ifdef EH_DUAL_HOST_REQUIRE_PEER
        last_announcement = resolve_start;
#endif
        return;
    }
    if (timer_elapsed32(resolve_start) < EH_RESOLVE_DEBOUNCE_MS) {
        return;
    }
#ifdef EH_DUAL_HOST_REQUIRE_PEER
    if (eh_dual_host_is_preferred()) {
        // A live preferred initiator can reach the other RX line even when
        // neither half is running the ordinary target responder yet.
        if (timer_elapsed32(last_announcement) >= EH_DUAL_HOST_ANNOUNCE_INTERVAL_MS) {
            last_announcement = timer_read32();
            soft_serial_dual_host_announce(is_keyboard_left());
        }
    } else if (soft_serial_dual_host_peer_announced(!is_keyboard_left())) {
        resolve_start = 0;
        eh_dual_host_become_slave();
    }
#else
    resolve_start = 0;
    if (eh_dual_host_is_preferred()) {
        dprintln("EH dual-host: preferred master, keeping role");
    } else {
        // Transport dead for longer than the debounce: the master/master deadlock
        // (both halves on live hosts). The non-preferred half yields. A healthy
        // pair whose cable blinks longer than the debounce self-recovers instead:
        // become_slave() re-arms the split watchdog, both halves reset and the
        // next boot re-resolves — no permanent lockout.
        eh_dual_host_become_slave();
    }
#endif
}

#ifndef EH_DUAL_HOST_KEYMAP_PULL
// Push the dynamic keymap matrix to the peer (Phenom family); the peer applies
// it from the RPC worker via dual_host_keymap_write_rpc. Gated out when the
// keyboard pulls instead (EH_DUAL_HOST_KEYMAP_PULL, sm62).
static bool eh_dual_host_push_keymap(void) {
    static uint8_t buf[EH_KEYMAP_HDR_LEN + EH_KEYMAP_CHUNK];
    uint32_t start = nvm_dynamic_keymap_transfer_start();
    uint32_t end   = nvm_dynamic_keymap_transfer_end();
    for (uint32_t off = start; off <= end;) {
        uint32_t remain = end - off + 1;
        uint16_t len    = remain > EH_KEYMAP_CHUNK ? (uint16_t)EH_KEYMAP_CHUNK : (uint16_t)remain;
        buf[0] = (uint8_t)off;
        buf[1] = (uint8_t)(off >> 8);
        buf[2] = (uint8_t)(off >> 16);
        buf[3] = (uint8_t)(off >> 24);
        buf[4] = (uint8_t)len;
        buf[5] = (uint8_t)(len >> 8);
        nvm_dynamic_keymap_read_buffer(off, len, buf + EH_KEYMAP_HDR_LEN);
        uint8_t ack = 0;
        if (!transaction_rpc_exec(RPC_DUAL_HOST_KEYMAP_WRITE, (uint8_t)(EH_KEYMAP_HDR_LEN + len), buf, 1, &ack) || ack != 1) {
            dprintf("EH dual-host: keymap sync failed at offset %lu\n", (unsigned long)off);
            return false;
        }
        off += len;
    }
    return true;
}

static bool eh_dual_host_sync_layout_options(uint32_t raw) {
    if (eh_sync_settings(EH_DUAL_HOST_CONFIG_RPC, sizeof(raw), &raw)) return true;
    // The first request may only stage the exact word. Resending it polls the
    // mailbox without replacing the pending write or acknowledging it early.
    for (uint8_t attempt = 0; attempt < 4; ++attempt) {
        wait_ms(50);
        if (eh_sync_settings(EH_DUAL_HOST_CONFIG_RPC, sizeof(raw), &raw)) return true;
    }
    return false;
}
#endif // !EH_DUAL_HOST_KEYMAP_PULL

#ifdef EH_DUAL_HOST_KEYMAP_PULL
static bool eh_local_restore_pending;

// Stage a preference once, then poll for the actual flash result. The second
// byte of a stage request says whether this half must pull after its reboot.
// A one-byte request checks the status of the matching staged preference.
static bool eh_dual_host_sync_pref(uint8_t pref, bool pull_needed) {
    uint8_t req[] = {pref, pull_needed};
    uint8_t ack = 0;
    if (!transaction_rpc_exec(EH_DUAL_HOST_CONFIG_RPC, sizeof(req), req, 1, &ack) || ack != 1) return false;
    for (uint8_t attempt = 0; attempt < 4; attempt++) {
        wait_ms(50);
        ack = 0;
        if (transaction_rpc_exec(EH_DUAL_HOST_CONFIG_RPC, 1, req, 1, &ack) && ack == 1) return true;
    }
    return false;
}
#endif

static void eh_dual_host_perform_swap(void) {
    dprintln("EH dual-host: swap requested");

    if (!is_transport_connected()) {
        dprintln("EH dual-host: swap aborted, no link to the peer");
        return; // nothing to sync with; the flag stays untouched
    }

    uint8_t  old_pref = eh_dual_host_pref_read();
#ifndef EH_DUAL_HOST_KEYMAP_PULL
    uint32_t old_raw  = via_get_layout_options(); // layout word carrying the OLD pref
#endif
    uint8_t  new_pref = is_keyboard_left() ? EH_DUAL_HOST_PREF_RIGHT : EH_DUAL_HOST_PREF_LEFT;

    // 1. Release everything towards the current host.
    clear_keyboard();
    wait_ms(20);

    // 2. Sync the dynamic keymap FIRST. It does not depend on the preference,
    //    and doing it before any pref write keeps the swap atomic: if it fails,
    //    nothing has been committed on either half and both stay consistent.
    //    NOTE: only the keymap matrix is synced (read/update_buffer are bounded
    //    to it); encoders, QMK settings, tap dance, combos, key overrides and
    //    macros are NOT carried over — a known PoC limitation.
    //    nvm_dynamic_keymap_update_buffer also applies the Vial-locked QK_BOOT
    //    scrub, so a locked peer receives QK_BOOT entries scrubbed — acceptable.
#ifndef EH_DUAL_HOST_KEYMAP_PULL
    if (!eh_dual_host_push_keymap()) {
        dprintln("EH dual-host: swap aborted, keymap sync failed");
        return; // nothing committed; both halves keep old pref and keymap
    }
#else
    // sm62 (pull): nothing is pushed here. The incoming master pulls the keymap
    // from the demoted peer after its own reboot, triggered by the
    // keymap_sync_needed flag it is about to receive in the preference record.
#endif

    // 3. Commit the preference: write it locally, then push it to the peer.
    #ifndef EH_DUAL_HOST_KEYMAP_PULL
    eh_dual_host_pref_write(new_pref);
    // Phenom: the preference rides in the VIA layout-options word. Wait for
    // actual application; the RPC only stages the first request.
    uint32_t raw = via_get_layout_options();
    if (!eh_dual_host_sync_layout_options(raw)) {
        // The peer did not take the new pref. Roll back locally and best-effort
        // re-push the OLD pref, so a lost ack after the peer DID commit cannot
        // leave the halves disagreeing (which would deadlock the next boot).
        dprintln("EH dual-host: swap aborted, peer refused the layout sync");
        eh_dual_host_pref_write(old_pref);
        (void)eh_dual_host_sync_layout_options(old_raw);
        return;
    }
#else
    // The local keymap is authoritative and must never be pulled on rollback.
    if (!eh_dual_host_pref_write_sm62(new_pref, false) || !eh_dual_host_sync_pref(new_pref, true)) {
        dprintln("EH dual-host: swap aborted, preference not committed on both halves");
        eh_local_restore_pending = true;
        eh_swap_old_pref = old_pref;
        return;
    }
#endif

    // 4. Ask the peer to reset into master. It reboots, re-enumerates on its own
    //    (now-live) host and comes up as the preferred master. We then step down
    //    to slave WITHOUT rebooting: there is no both-master window to resolve and
    //    the resolve debounce never runs, so the swap lands in ~1s instead of ~4s.
    //    The ordering is safe — the peer defers its reset by 100ms
    //    (matrix_slave_scan_user) while our become_slave() hand-off takes ~40ms,
    //    so we are already the slave when the peer reboots; and even if that ever
    //    races it self-corrects (we demote within milliseconds and the peer's link
    //    recovers well inside the debounce). The peer's reset is retried: a dropped
    //    frame would leave the peer master while we demote to slave — both halves
    //    slave, dead until a power-cycle.
    bool peer_reset_acked = false;
    for (int attempt = 0; attempt < 3 && !peer_reset_acked; attempt++) {
        uint8_t a = 0;
        peer_reset_acked = transaction_rpc_exec(RPC_DUAL_HOST_RESET, 0, NULL, 1, &a) && a == 1;
        if (!peer_reset_acked) {
            wait_ms(50);
        }
    }

#ifdef EH_SWAP_CONFIRM
    if (!peer_reset_acked) {
        dprintln("EH dual-host: reset reply lost; waiting for handoff or rollback");
    }
    // The peer may have reset even if its reply was lost. Arm the rollback
    // before demoting; only a committed keymap cancels it.
    eh_swap_old_pref     = old_pref;
    eh_swap_confirm_recv = false;
    eh_confirm_expired   = false;
    eh_confirm_start     = timer_read32();
    eh_awaiting_confirm  = true;
    eh_dual_host_become_slave();
#else
    if (peer_reset_acked) {
        // Hot demote: the peer reboots into master and reconnects to us.
        eh_dual_host_become_slave();
    } else {
        // The peer will not reset, so demoting now would strand both halves as
        // slaves. Fall back to a self-reboot: the peer keeps its old role, the
        // committed preference re-resolves on the next boot, and the swap simply
        // did not take this time.
        dprintln("EH dual-host: WARNING peer did not ack reset; power-cycle it if the swap did not take");
        wait_ms(100);
        mcu_reset();
    }
#endif
}

#ifdef EH_DUAL_HOST_KEYMAP_PULL
/*
 * sm62 client-side keymap pull. After a swap the new master boots with a
 * stale/factory keymap; the committed preference record carries ksn=1
 * (keymap_sync_needed), so on the first main-loop ticks it fetches the whole
 * keymap image from the demoted peer (which serves it read-only via
 * dual_host_keymap_pull_rpc), CRC-checks every chunk, and only then applies the
 * complete image in one main-loop update_buffer and clears ksn. A chunk that
 * fails EH_PULL_MAX_RETRY times aborts WITHOUT applying anything, so a corrupt
 * image can never reach NVM; #44 auto-reverses off eh_pull_aborted.
 * EH_PULL_IMAGE_SIZE is the same expression transfer_end() returns, so the
 * staging buffer always matches the transfer region exactly.
 */
#define EH_PULL_IMAGE_SIZE (DYNAMIC_KEYMAP_LAYER_COUNT * MATRIX_ROWS * MATRIX_COLS * 2)
#define EH_PULL_BUDGET     4 // chunks per tick; keeps split-watchdog pings + display fed
#define EH_PULL_MAX_RETRY  3

static uint8_t  eh_pull_image[EH_PULL_IMAGE_SIZE]; // whole-image staging (keymap matrix)
static uint8_t  eh_pull_resp[EH_KEYMAP_CHUNK + 2]; // one chunk + its crc16
static bool     eh_pull_active;
static bool     eh_pull_checked; // ksn latched once per boot
static bool     eh_pull_wanted;  // ksn was 1 -> a pull is due this boot
static bool     eh_pull_aborted; // 1 = gave up; #44 auto-reverses
static uint32_t eh_pull_next;    // next offset to fetch (transfer_start() == 0)
static uint32_t eh_pull_end;     // inclusive last offset
static uint8_t  eh_pull_retry;
static uint32_t eh_pull_started;
#ifdef EH_SWAP_CONFIRM
static bool     eh_pull_committed;
#endif

static bool eh_dual_host_apply_keymap(void) {
    if (!sm62_flash_begin()) return false;
    nvm_dynamic_keymap_update_buffer(0, EH_PULL_IMAGE_SIZE, eh_pull_image);
    // Cover the nested EEPROM operations with one admission. Only a successful
    // write may clear the pending flag; report completion after both commits.
    bool ok = sm62_flash_end();
    return ok && eh_dual_host_pref_clear_ksn_sm62();
}

static void eh_dual_host_pull_task(void) {
    if (eh_pull_aborted || !is_keyboard_master()) return;
    if (!eh_pull_checked) { // read the record once per boot, not every tick
        eh_pull_checked = true;
        eh_pull_wanted  = eh_dual_host_pref_read_ksn_sm62() != 0;
        eh_pull_started = timer_read32();
    }
    if (!eh_pull_wanted) return; // no sync due (or this boot's pull already finished)
#ifdef EH_SWAP_CONFIRM
    if (eh_pull_committed && timer_elapsed32(eh_pull_started) < EH_SWAP_PULL_MS) {
        // Retry lost responses without rewriting flash. Even if the reply is
        // lost, delivery of the report itself is enough for the old master.
        uint8_t applied = EH_PULL_APPLIED, ack = 0;
        if (is_transport_connected() && transaction_rpc_exec(RPC_DUAL_HOST_KEYMAP_PULL, 1, &applied, 1, &ack) && ack == applied) {
            eh_pull_wanted = false;
        }
        return;
    }
    if (timer_elapsed32(eh_pull_started) >= EH_SWAP_PULL_MS) {
        // A live but unsynced incoming half must yield, too. Otherwise it and
        // the rebooted old master can BOTH consider themselves preferred.
        eh_pull_aborted = true;
        eh_dual_host_become_slave();
        return;
    }
#endif
    if (!is_transport_connected()) return;
    if (!eh_pull_active) {
        eh_pull_active = true;
        eh_pull_next   = nvm_dynamic_keymap_transfer_start(); // 0
        eh_pull_end    = nvm_dynamic_keymap_transfer_end();
        eh_pull_retry  = EH_PULL_MAX_RETRY;
    }
    for (uint8_t n = 0; n < EH_PULL_BUDGET && eh_pull_next <= eh_pull_end && !eh_pull_aborted; n++) {
        uint32_t remain = eh_pull_end - eh_pull_next + 1;
        uint16_t len    = remain > EH_KEYMAP_CHUNK ? (uint16_t)EH_KEYMAP_CHUNK : (uint16_t)remain;
        uint8_t  req[EH_KEYMAP_HDR_LEN];
        req[0] = (uint8_t)eh_pull_next;         req[1] = (uint8_t)(eh_pull_next >> 8);
        req[2] = (uint8_t)(eh_pull_next >> 16); req[3] = (uint8_t)(eh_pull_next >> 24);
        req[4] = (uint8_t)len;                  req[5] = (uint8_t)(len >> 8);
        if (!transaction_rpc_exec(RPC_DUAL_HOST_KEYMAP_PULL, EH_KEYMAP_HDR_LEN, req, (uint8_t)(len + 2), eh_pull_resp)) {
            if (--eh_pull_retry == 0) { eh_pull_active = false; return; }
            continue;
        }
        uint16_t want = (uint16_t)eh_pull_resp[len] | ((uint16_t)eh_pull_resp[len + 1] << 8);
        if (want != eh_pref_crc16(eh_pull_resp, (uint8_t)len)) {
            if (--eh_pull_retry == 0) { eh_pull_active = false; return; }
            continue;
        }
        for (uint16_t i = 0; i < len; i++) eh_pull_image[eh_pull_next + i] = eh_pull_resp[i];
        eh_pull_next += len;
        eh_pull_retry = EH_PULL_MAX_RETRY;
    }
    if (eh_pull_next > eh_pull_end && eh_dual_host_apply_keymap()) {
#ifdef EH_SWAP_CONFIRM
        eh_pull_committed = true;
#else
        eh_pull_wanted = false;
#endif
    }
}
#endif // EH_DUAL_HOST_KEYMAP_PULL

#ifdef EH_SWAP_CONFIRM
// Only a completion report from the incoming master disarms rollback.
static void eh_dual_host_confirm_task(void) {
    split_shared_memory_lock();
    bool confirmed = eh_swap_confirm_recv;
    eh_swap_confirm_recv = false;
    if (eh_awaiting_confirm && !confirmed && timer_elapsed32(eh_confirm_start) > EH_SWAP_CONFIRM_MS) {
        eh_confirm_expired = true;
    }
    bool expired = eh_confirm_expired;
    split_shared_memory_unlock();
    if (!eh_awaiting_confirm) return;
    if (confirmed) {
        eh_awaiting_confirm = false;
        return;
    }
    if (expired && eh_dual_host_pref_write_rollback_sm62(eh_swap_old_pref)) {
        eh_awaiting_confirm = false;
        mcu_reset();
    }
}

// After a rolled-back swap re-took master, re-push the restored pref to the peer
// so both halves agree (closes the both-preferred deadlock, critic B3). Gated on
// the transport being up: the peer is a slave here, so the push reaches it even
// when it has no host. The reconcile flag clears only on a peer ack.
static void eh_dual_host_reconcile_task(void) {
    static uint32_t last_try;
    if (!is_keyboard_master() || !is_transport_connected()) return;
    if (timer_elapsed32(last_try) < 500u) return;
    last_try = timer_read32();
    if (!eh_dual_host_pref_read_reconcile_sm62()) return;
    if (eh_dual_host_sync_pref(eh_dual_host_pref_read(), false)) {
        (void)eh_dual_host_pref_clear_reconcile_sm62();
    }
}
#endif // EH_SWAP_CONFIRM

void eh_dual_host_task(void) {
#ifdef EH_SWAP_CONFIRM
    if (eh_local_restore_pending) {
        eh_local_restore_pending = !eh_dual_host_pref_write_rollback_sm62(eh_swap_old_pref);
        return;
    }
#endif
    if (swap_pending) {
        swap_pending = false;
        eh_dual_host_perform_swap();
        return;
    }
#ifdef EH_SWAP_CONFIRM
    // Post-rollback: re-push the restored pref to the peer (closes B3). Runs on
    // the re-taken master; no-op unless the reconcile flag survived a rollback.
    // NOTE: the confirm task is deliberately NOT here. matrix_post_scan routes
    // SLAVES to matrix_slave_scan_kb (not matrix_scan_kb), so a half demoted for
    // a swap never runs this task again -- eh_dual_host_confirm_task() is called
    // from matrix_slave_scan_user() instead, where it actually executes on the
    // demoted (slave) half that needs to watch the confirmation deadline.
    eh_dual_host_reconcile_task();
#endif
#ifdef EH_DUAL_HOST_KEYMAP_PULL
    eh_dual_host_pull_task();
#endif
    eh_dual_host_resolve_role();
}

#ifndef EH_DUAL_HOST_KEYMAP_PULL
// Peer-side handler for the Phenom push: writes an incoming keymap chunk into
// local NVM. Gated out when the keyboard pulls instead (sm62), where the peer
// only serves reads and never writes NVM from the RPC worker.
static void dual_host_keymap_write_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    bool ok = false;
    if (in_len >= EH_KEYMAP_HDR_LEN && in_data != NULL) {
        const uint8_t *in = (const uint8_t *)in_data;
        uint32_t off = (uint32_t)in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
        uint16_t len = (uint16_t)(in[4] | ((uint16_t)in[5] << 8));
        uint32_t region_end = nvm_dynamic_keymap_transfer_end(); // last valid byte
        // Acknowledge honestly: update_buffer silently discards out-of-range
        // writes, so only claim ok when [off, off+len) really lands in-region.
        if ((uint16_t)in_len == (uint16_t)(EH_KEYMAP_HDR_LEN + len) &&
            (uint64_t)off + len <= (uint64_t)region_end + 1) {
            // update_buffer takes a non-const pointer but only reads from it.
            nvm_dynamic_keymap_update_buffer(off, len, (uint8_t *)(in + EH_KEYMAP_HDR_LEN));
            ok = true;
        } else {
            dprintf("EH dual-host: keymap write out of range, off=%lu len=%u\n", (unsigned long)off, len);
        }
    }
    if (out_len >= 1 && out_data != NULL) {
        ((uint8_t *)out_data)[0] = ok ? 1 : 0;
    }
}
#endif // !EH_DUAL_HOST_KEYMAP_PULL

#ifdef EH_DUAL_HOST_KEYMAP_PULL
// Peer-side server for the sm62 pull. The new master requests one keymap chunk
// by offset; this half serves it READ-ONLY out of its own NVM. No flash write
// happens here, so — unlike the phenom push (dual_host_keymap_write_rpc) — it is
// safe to run directly in the RPC worker. The requester knows len, so it reads
// len+2 bytes back and checks the CRC; a dropped/corrupt frame fails the check
// and the chunk is retried (bounded), then the swap auto-reverses (#44).
//   request  (i2t): offset(u32 LE) + len(u16 LE)          = EH_KEYMAP_HDR_LEN
//   response (t2i): payload(len) + crc16(payload)(u16 LE) = len + 2
// Out-of-range / short buffer: out_data is left untouched, so the requester's
// CRC check fails rather than applying a partial or wrong-region chunk.
static void dual_host_keymap_pull_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
#ifdef EH_SWAP_CONFIRM
    if (in_len == 1 && out_len == 1 && in_data != NULL && out_data != NULL &&
        *(const uint8_t *)in_data == EH_PULL_APPLIED) {
        // The serial worker already owns the split mutex. Never write NVM here.
        *(uint8_t *)out_data = 0;
        if (!eh_confirm_expired) {
            eh_swap_confirm_recv = true;
            *(uint8_t *)out_data = EH_PULL_APPLIED;
        }
        return;
    }
#endif
    if (in_len >= EH_KEYMAP_HDR_LEN && in_data != NULL && out_data != NULL) {
        const uint8_t *in = (const uint8_t *)in_data;
        uint32_t off = (uint32_t)in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
        uint16_t len = (uint16_t)(in[4] | (in[5] << 8));
        uint32_t start = nvm_dynamic_keymap_transfer_start();
        uint32_t end   = nvm_dynamic_keymap_transfer_end();
        if (off >= start && (uint64_t)off + len <= (uint64_t)end + 1 &&
            (uint32_t)len + 2u <= out_len) {
            uint8_t *payload = (uint8_t *)out_data;
            nvm_dynamic_keymap_read_buffer(off, len, payload);
            uint16_t crc = eh_pref_crc16(payload, (uint8_t)len);
            payload[len]     = (uint8_t)(crc & 0xFF);
            payload[len + 1] = (uint8_t)(crc >> 8);
        }
    }
}
#endif // EH_DUAL_HOST_KEYMAP_PULL

#ifdef EH_DUAL_HOST_KEYMAP_PULL
/*
 * sm62 preference sync. The half that is ABOUT to become master receives the new
 * preferred-master byte from the demoting master. sm62 has flash_guard, so the
 * RPC worker may NOT write NVM: the worker only stages the byte, and the main
 * loop (matrix_slave_scan_user) commits {pref, ksn=1} to flash and raises
 * eh_cfg_applied. The reset RPC gates on eh_cfg_applied so the peer can never
 * reboot before the record is committed -- a reboot into the old pref would
 * leave both halves pointing at the old master and deadlock the next boot.
 * Mirrors the app-layout stage-in-worker / apply-in-main-loop split.
 */
static uint8_t eh_cfg_staged_pref;
static bool    eh_cfg_staged_pull;
static bool    eh_cfg_staged;
static bool    eh_cfg_applied;
static uint32_t eh_cfg_generation;

static void dual_host_config_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (out_len != 1 || out_data == NULL) return;
    uint8_t *ack = out_data;
    *ack = 0;
    if (in_data == NULL) return;
    const uint8_t *in = in_data;
    // These callbacks run under the split shared-memory mutex and cannot be
    // allowed to replace a preference whose reset has already been accepted.
    if (in_len == 2 && in[0] <= EH_DUAL_HOST_PREF_RIGHT && in[1] <= 1 && !reset_pending) {
        eh_cfg_staged_pref = in[0];
        eh_cfg_staged_pull = in[1] != 0;
        eh_cfg_staged = true;
        eh_cfg_applied = false;
        eh_cfg_generation++;
        *ack = 1; // staged only
    } else if (in_len == 1 && in[0] == eh_cfg_staged_pref && eh_cfg_applied) {
        *ack = 1; // actually committed
    }
}

static void eh_dual_host_cfg_apply_staged(void) {
    split_shared_memory_lock();
    bool staged = eh_cfg_staged;
    uint8_t pref = eh_cfg_staged_pref;
    bool pull = eh_cfg_staged_pull;
    uint32_t generation = eh_cfg_generation;
    eh_cfg_staged = false;
    split_shared_memory_unlock();
    if (!staged) return;

    bool saved = eh_dual_host_pref_write_sm62(pref, pull);
    split_shared_memory_lock();
    if (generation == eh_cfg_generation) eh_cfg_applied = saved;
    split_shared_memory_unlock();
}
#endif // EH_DUAL_HOST_KEYMAP_PULL

static void dual_host_reset_rpc(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
#ifdef EH_DUAL_HOST_KEYMAP_PULL
    // sm62: do not let the peer reboot before the staged preference record is
    // committed to flash (main loop). ack=0 makes the master retry until then;
    // without this gate a reboot could precede the write and the next boot would
    // resolve back to the old master.
    if (!eh_cfg_applied || !eh_cfg_staged_pull) {
        if (out_len >= 1 && out_data != NULL) ((uint8_t *)out_data)[0] = 0;
        return;
    }
#endif
    if (out_len >= 1 && out_data != NULL) {
        ((uint8_t *)out_data)[0] = 1;
    }
    // Defer the reset so the ack reaches the master before we disappear.
    reset_pending       = true;
    reset_pending_since = timer_read32();
}

void eh_dual_host_post_init(void) {
#ifndef EH_DUAL_HOST_KEYMAP_PULL
    transaction_register_rpc(RPC_DUAL_HOST_KEYMAP_WRITE, dual_host_keymap_write_rpc);
#else
    transaction_register_rpc(RPC_DUAL_HOST_KEYMAP_PULL, dual_host_keymap_pull_rpc);
    // sm62: the incoming master receives the new preferred-master byte here (the
    // worker stages it, the main loop commits it -- flash_guard forbids an NVM
    // write from the worker). phenom rides RPC_PHENOM_CONFIG's existing
    // housekeeping handler instead, so it registers nothing here.
    transaction_register_rpc(EH_DUAL_HOST_CONFIG_RPC, dual_host_config_rpc);
#endif
    transaction_register_rpc(RPC_DUAL_HOST_RESET, dual_host_reset_rpc);
}

void eh_dual_host_request_swap(void) {
    if (!is_keyboard_master()) {
        return; // key events are only processed on the master anyway
    }
    swap_pending = true;
}

void matrix_slave_scan_user(void) {
#if defined(RGBLIGHT_ENABLE) && defined(RGBLIGHT_LAYERS)
    // Keep the per-layer RGB mask in step with the layer state. PUT_LAYER_STATE
    // assigns layer_state on the slave without firing a layer callback, and
    // PUT_RGBLIGHT only re-sends when the master sets its change flags (cleared
    // after the first successful push) -- so a half demoted at runtime by
    // EH_SWAP_MASTER keeps its stale master-era mask and the two halves light up
    // in different layer colours. layer_state tracks the master (assigned
    // unconditionally whenever the master sends it), so re-derive the mask here
    // whenever it changes: idempotent, self-healing, free while idle.
    static layer_state_t last_rgb_layer_state = 0;
    layer_state_t cur = layer_state | default_layer_state;
    if (cur != last_rgb_layer_state) {
        last_rgb_layer_state = cur;
        layer_state_set_rgb(cur);
    }
#endif
    // Keep resets and persistent writes out of a display-driven scan.
#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
    extern bool phenom_lcd_local_scan_active(void);
    if (phenom_lcd_local_scan_active()) return;
#endif
#ifdef EH_DUAL_HOST_KEYMAP_PULL
    // sm62: commit the preference record the RPC worker staged BEFORE honouring a
    // deferred reset. (a)-then-(b) within one scan guarantees {pref, ksn=1} is on
    // flash before the peer reboots into master; eh_cfg_applied also un-gates the
    // reset RPC on this side.
    eh_dual_host_cfg_apply_staged();
#endif
#ifdef EH_SWAP_CONFIRM
    // sm62: this half demoted for a swap and is now a SLAVE. matrix_post_scan
    // routes slaves to matrix_slave_scan_kb here (NOT to matrix_scan_kb), so
    // eh_dual_host_task() -- and the swap-confirmation logic in it -- would never
    // run on us again. Poll the confirmation deadline on this slave hook: proof
    // (the new master's completion report, latched in dual_host_keymap_pull_rpc)
    // cancels the rollback; expiry (the target had no host) rolls the pref back
    // and re-takes master. Must run on the slave, hence here and not in
    // eh_dual_host_task (which is master-only).
    eh_dual_host_confirm_task();
#endif
    // Runs on the slave every matrix scan: honour a deferred reset commit.
#ifdef EH_DUAL_HOST_KEYMAP_PULL
    split_shared_memory_lock();
#endif
    bool reset_due = reset_pending && timer_elapsed32(reset_pending_since) > 100;
#ifdef EH_DUAL_HOST_KEYMAP_PULL
    split_shared_memory_unlock();
#endif
    if (reset_due) {
        mcu_reset();
    }
}

#endif // EH_DUAL_HOST_ENABLE