// Copyright 2026 Ergohaven contributors
// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Dual-host support for wired split Ergohaven keyboards (Phenom family).
 *
 * Every half has its own USB connector. In the classic single-computer setup
 * exactly one half enumerates against a host and boots as master; the other
 * half is a slave fed over the inter-half cable. When both halves are plugged
 * into two computers at the same time, both would boot as master and the split
 * link dead-locks: nobody answers the other's transactions.
 *
 * This module resolves that situation and lets the user pick which computer
 * the keyboard serves:
 *
 *  - Deterministic role resolution: when both halves boot as master (both
 *    plugged into live hosts) the split link dead-locks and the transport
 *    stays disconnected. Each half locally
 *    compares its persisted "preferred master" bit against its own handedness
 *    (SPLIT_HAND_PIN / GP29). After a debounce longer than the transport
 *    connect window the preferred half keeps master and the other demotes to
 *    slave at runtime (usb_disconnect + slave serial thread), exactly like the
 *    classic QMK slave. Both halves read the same preference. On full-duplex
 *    boards with EH_DUAL_HOST_REQUIRE_PEER the preferred initiator announces
 *    its side before the other initiator can yield.
 *  - EH_SWAP_MASTER hotkey: persists the other side as preferred, pushes the
 *    dynamic keymap to the peer, then asks the peer to reset into master while
 *    this half steps down to slave at runtime — no reboot on this side. The
 *    peer re-enumerates on its own host and reconnects to us; since we are
 *    already the slave when it reboots there is no both-master window and the
 *    resolve debounce never runs, so the swap lands in ~1s instead of ~4s.
 *
 * The preferred-master bit lives in bit EH_DUAL_HOST_PREF_BIT of the VIA
 * layout-options word. That word is already synchronized master->slave over
 * RPC_PHENOM_CONFIG by the Phenom housekeeping task, so flag propagation is
 * free. In the Phenom V2 layout schema bits 26..30 are unused (bit 31 is the
 * schema marker); coordinate with Ergohaven before claiming more of them.
 *
 * Hot-swap scope: the half stepping down (old master) does so at runtime with
 * no reboot. The half taking over still reboots, because as a slave its USB was
 * disconnected and must re-enumerate against its host anyway — a ~0.5-1s floor
 * no software removes. A fully reboot-free swap would additionally need runtime
 * slave->master promotion (restart_usb_driver + an initiator-thread hand-off on
 * RP2040); deliberately left out — the vendor restart_usb_driver has no RP2040
 * tuning and serial.h exposes no clean target->initiator switch, so it is a
 * hardware-iteration rabbit hole rather than a code change.
 *
 * Known limitations (PoC scope):
 *  - Only the dynamic keymap matrix is synced to the peer on swap. Encoders,
 *    QMK settings, tap dance, combos, key overrides and recorded macros are
 *    NOT carried over; re-configure them in the host app after a swap.
 *  - A Vial-locked peer receives QK_BOOT entries scrubbed during keymap sync
 *    (update_buffer applies the lock scrub), so "Reboot" bindings on the peer
 *    disappear after the first swap.
 *  - Without EH_DUAL_HOST_REQUIRE_PEER, a NON-preferred half that boots with
 *    its peer completely absent (cable unplugged / peer unpowered) yields the
 *    master role and stops enumerating;
 *    recovery is to reconnect the peer and power-cycle the yielded half. A
 *    healthy pair whose cable blinks longer than the debounce yields too, but
 *    self-recovers: become_slave() re-arms the split watchdog, both halves reset
 *    and the next boot re-resolves. We deliberately do NOT gate demotion on
 *    "the link was ever up": is_transport_connected() already reads true at boot
 *    (connection_errors == 0) even inside a deadlock, so such a gate mis-fires
 *    and blocks resolution — it broke the master swap in hardware testing.
 */
#pragma once

#ifdef EH_DUAL_HOST_ENABLE

#include <stdint.h>

#define EH_DUAL_HOST_PREF_BIT   28u
#define EH_DUAL_HOST_PREF_MASK  (1u << EH_DUAL_HOST_PREF_BIT)

#define EH_DUAL_HOST_PREF_LEFT  0u
#define EH_DUAL_HOST_PREF_RIGHT 1u

// How long a master waits with the transport dead before it concludes "I am in
// a master/master deadlock" and resolves by preference. Must be comfortably
// longer than any transient a healthy pair recovers from on its own (slow boot
// handshake, brief cable blink) so it is never demoted. phenom_mini raises
// SPLIT_USB_TIMEOUT to 5000 for slow USB host enumeration from split-cable VBUS
// backfeed; that stretches host enumeration, not this master<->slave window, so
// the debounce is unchanged.
#ifndef EH_RESOLVE_DEBOUNCE_MS
#define EH_RESOLVE_DEBOUNCE_MS 3000u
#endif

// Transaction id used to synchronise the persisted "preferred master" setting
// from the outgoing master to its peer at swap time. The Phenom family reuses
// RPC_PHENOM_CONFIG: housekeeping already pushes the whole VIA config word
// master<->slave, so the preference bit piggybacks on it for free. A keyboard
// without that word (sm62: VIA_EEPROM_LAYOUT_OPTIONS_SIZE defaults to 1, so the
// preference bit would be silently dropped) defines its own id and syncs a
// dedicated preference record instead. See SM62_DUAL_HOST_DESIGN.md.
#ifndef EH_DUAL_HOST_CONFIG_RPC
#define EH_DUAL_HOST_CONFIG_RPC RPC_PHENOM_CONFIG
#endif

// Keymap transfer direction at swap. Default (Phenom family): the outgoing
// master PUSHES the dynamic keymap to the peer before committing the
// preference, and the peer applies it straight from the RPC worker. Define
// EH_DUAL_HOST_KEYMAP_PULL (sm62) to instead have the INCOMING master PULL the
// keymap from the demoted peer after its own reboot: sm62's flash admission
// forbids NVM writes from the RPC worker, so the peer cannot apply a push but
// it can serve reads. The incoming master learns to pull from a
// keymap_sync_needed flag carried in the preference record.
//#define EH_DUAL_HOST_KEYMAP_PULL

// Called from keyboard_post_init_kb: registers the dual-host RPC handlers.
void eh_dual_host_post_init(void);

// Called from matrix_scan_kb every tick (masters only in practice).
void eh_dual_host_task(void);

// Called from process_record_kb for EH_SWAP_MASTER keydown.
void eh_dual_host_request_swap(void);

#endif // EH_DUAL_HOST_ENABLE