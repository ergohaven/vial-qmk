#!/usr/bin/env python3
"""Dual-host role-resolution tests; source-backed, no device access.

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
  * a healthy link never demotes; a slave is a no-op.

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

/* Constants mirrored from keyboards/ergohaven/src/eh_dual_host.h */
#define EH_DUAL_HOST_PREF_BIT   28u
#define EH_DUAL_HOST_PREF_MASK  (1u << EH_DUAL_HOST_PREF_BIT)
#define EH_DUAL_HOST_PREF_LEFT  0u
#define EH_DUAL_HOST_PREF_RIGHT 1u
#define EH_RESOLVE_DEBOUNCE_MS  3000u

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
static void eh_dual_host_become_slave(void){ demoted = true; }
"""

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

    puts("PASS dual-host role resolution: pref picks one master; deadlock demotes non-preferred; boot transient does not block resolve (regression); debounce respected; healthy link + slave no-op");
    return 0;
}
"""

c = O / "dual_host_resolve.c"
c.write_text(pre + prod + main)
exe = O / "dual_host_resolve"
cmd = ["gcc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
       "-Wno-unused-parameter", "-fsanitize=undefined", str(c), "-o", str(exe)]
p = subprocess.run(cmd, capture_output=True, text=True)
(O / "build.log").write_text(p.stdout + p.stderr)
assert p.returncode == 0, p.stderr

p = subprocess.run([str(exe)], capture_output=True, text=True, timeout=5)
(O / "result.log").write_text(p.stdout + p.stderr)
print(p.stdout + p.stderr)
resolve_ok = (p.returncode == 0)

# ---- Part 2: sm62 swap-guard unit test (EH_DUAL_HOST_HOST_GUARD) ----
# Extracts the REAL dual_host_config_rpc and checks the boot-latch guard that
# fixes the both-slaves brick: a half that came up WITHOUT a live host must
# refuse the preference sync (ack=0, stage nothing) so the demoting master rolls
# its pref back and stays master, instead of rebooting a host-less peer into a
# slave it cannot serve. Host-present half must accept (ack=1, staged, commit
# deferred to the main loop).
guard_pre = r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>

#define dprintln(...) ((void)0)

/* sm62 module statics dual_host_config_rpc touches. eh_host_at_boot is the
 * boot host-detect latch the guard reads; the rest is the stage/commit
 * handshake (worker stages, main loop commits). */
static uint8_t eh_cfg_staged_pref;
static bool    eh_cfg_staged;
static bool    eh_cfg_applied;
static bool    eh_host_at_boot;
"""

guard_prod = body(SRC, "static void dual_host_config_rpc(")

guard_main = r"""
int main(void){
    uint8_t in_byte = 1; /* pref = RIGHT */
    uint8_t out;

    /* Host-less half: refuse, stage nothing, leave a previously staged pref
     * byte untouched (a refused sync must not clobber state). */
    eh_host_at_boot = false;
    eh_cfg_staged = false; eh_cfg_applied = false; eh_cfg_staged_pref = 0xEE;
    out = 0xFF;
    dual_host_config_rpc(1, &in_byte, 1, &out);
    assert(out == 0);                  /* ack = 0 -> master rolls back */
    assert(eh_cfg_staged == false);    /* nothing staged */
    assert(eh_cfg_staged_pref == 0xEE);

    /* Host-present half: accept, stage the byte, defer the commit. */
    eh_host_at_boot = true;
    eh_cfg_staged = false; eh_cfg_applied = false;
    out = 0xFF;
    dual_host_config_rpc(1, &in_byte, 1, &out);
    assert(out == 1);                  /* ack = 1 */
    assert(eh_cfg_staged == true);
    assert(eh_cfg_staged_pref == 1);
    assert(eh_cfg_applied == false);   /* commit happens in the main loop */

    puts("PASS dual-host swap guard: host-less half refuses pref sync (ack=0, nothing staged); host-present half accepts (ack=1, staged, commit deferred)");
    return 0;
}
"""

gc = O / "dual_host_guard.c"
gc.write_text(guard_pre + guard_prod + guard_main)
gexe = O / "dual_host_guard"
gcmd = ["gcc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
        "-Wno-unused-parameter", "-DEH_DUAL_HOST_HOST_GUARD",
        "-fsanitize=undefined", str(gc), "-o", str(gexe)]
gp = subprocess.run(gcmd, capture_output=True, text=True)
(O / "guard_build.log").write_text(gp.stdout + gp.stderr)
assert gp.returncode == 0, gp.stderr

gp = subprocess.run([str(gexe)], capture_output=True, text=True, timeout=5)
(O / "guard_result.log").write_text(gp.stdout + gp.stderr)
print(gp.stdout + gp.stderr)
guard_ok = (gp.returncode == 0)

(O / "result.json").write_text(json.dumps({
    "compile_exit": 0,
    "test_exit": 0 if (resolve_ok and guard_ok) else 1,
    "resolve_test_exit": 0 if resolve_ok else 1,
    "guard_test_exit": 0 if guard_ok else 1,
    "source": "actual production eh_dual_host resolve/pref/config-rpc bodies; world + sm62 statics modelled",
}, indent=2))
raise SystemExit(0 if (resolve_ok and guard_ok) else 1)