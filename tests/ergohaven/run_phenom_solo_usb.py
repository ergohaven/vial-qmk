#!/usr/bin/env python3
"""Phenom rev1: run the production role decision and serial announcement with fake I/O."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
MODELS = ('phenom', 'phenom_mini', 'phenom_micro')


def body(src, signature):
    start = src.index(signature)
    pos = src.index('{', start) + 1
    depth = 1
    while depth:
        depth += (src[pos] == '{') - (src[pos] == '}')
        pos += 1
    return src[start:pos] + '\n'


PRE = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define dprintln(...) ((void)0)
static bool left, master, connected, preferred_left;
static uint32_t now, resolve_start;
static unsigned disconnects;
static unsigned tx_len, rx_len, rx_at;
static uint8_t tx[8], rx[8];
static uint32_t timer_read32(void) { return now; }
static uint32_t timer_elapsed32(uint32_t t) { return now - t; }
static bool is_keyboard_left(void) { return left; }
static bool is_keyboard_master(void) { return master; }
static bool is_transport_connected(void) { return connected; }
static bool eh_dual_host_is_preferred(void) { return is_keyboard_left() == preferred_left; }
static void eh_dual_host_become_slave(void) { master = false; ++disconnects; }
static bool __attribute__((unused)) serial_transport_send(const uint8_t *bytes, size_t count) {
    assert(count <= sizeof(tx));
    tx_len = count;
    memcpy(tx, bytes, count);
    return true;
}
static bool __attribute__((unused)) serial_transport_try_receive(uint8_t *bytes, size_t count) {
    if (rx_len - rx_at < count) return false;
    memcpy(bytes, rx + rx_at, count);
    rx_at += count;
    return true;
}
'''

MAIN = r'''
static void start(bool is_left, bool prefer_left, bool link_up) {
    left = is_left; preferred_left = prefer_left; master = true; connected = link_up;
    now = 100; resolve_start = 0; disconnects = 0; rx_at = rx_len = tx_len = 0;
}
static void wait_for_resolve(void) {
    eh_dual_host_resolve_role();
    now += EH_RESOLVE_DEBOUNCE_MS;
    eh_dual_host_resolve_role();
}
int main(void) {
    start(false, true, false);
    wait_for_resolve();
    assert(master && disconnects == 0 && "unplugged right half must stay on USB");
    now += 10000;
    eh_dual_host_resolve_role();
    assert(master && !disconnects && tx_len == 0);

    start(true, false, false);
    wait_for_resolve();
    assert(master && !disconnects && tx_len == 0);

    start(false, true, true);
    wait_for_resolve();
    assert(master && !disconnects && tx_len == 0);
#ifdef EH_DUAL_HOST_REQUIRE_PEER
    for (unsigned side = 0; side < 2; ++side) {
        start(side, side, false);
        wait_for_resolve();
        assert(master && !disconnects && tx_len == 4);
        uint8_t message[4];
        memcpy(message, tx, sizeof(message));
        tx_len = 0;
        eh_dual_host_resolve_role();
        assert(tx_len == 0 && "no announcement on every scan");
        now += EH_DUAL_HOST_ANNOUNCE_INTERVAL_MS;
        eh_dual_host_resolve_role();
        assert(tx_len == 4 && !disconnects);
        start(!side, side, false);
        wait_for_resolve();
        memcpy(rx, message, sizeof(message));
        rx[2] ^= 1; rx_len = sizeof(message);
        eh_dual_host_resolve_role();
        assert(master && !disconnects && "corrupt announcement");
        size_t used = rx_at;
        soft_serial_dual_host_announce(!side);
        rx_at = 0; rx_len = tx_len;
        memcpy(rx, tx, tx_len);
        eh_dual_host_resolve_role();
        assert(master && !disconnects && "local-side announcement or echo");
        assert(used > 0);
        rx_at = 0; rx_len = sizeof(message) - 1;
        memcpy(rx, message, sizeof(message));
        eh_dual_host_resolve_role();
        assert(master && !disconnects && "truncated announcement");
        rx_at = 0; rx_len = sizeof(message) + 1;
        rx[0] = 0x04; memcpy(rx + 1, message, sizeof(message));
        eh_dual_host_resolve_role();
        assert(!master && disconnects == 1 && "confirmed competing master yields");
    }
#endif
    puts("PASS Phenom rev1: solo USB survives on either half; healthy link unchanged; confirmed competing master only");
}
'''


def main():
    args = argparse.ArgumentParser()
    args.add_argument('--baseline', action='store_true')
    args.add_argument('--model', choices=MODELS, default=MODELS[0])
    options = args.parse_args()
    src = (ROOT / 'keyboards/ergohaven/src/eh_dual_host.c').read_text()
    hdr = (ROOT / 'keyboards/ergohaven/src/eh_dual_host.h').read_text()
    board = Path('keyboards/ergohaven') / options.model / 'rev1'
    config = (ROOT / board / 'config.h').read_text()
    flags = subprocess.check_output(
        ['make', '--no-print-directory', '-s', '-f', str(board / 'rules.mk'), '-f', '-', 'probe-opt-defs'],
        cwd=ROOT, input="probe-opt-defs:\n\t@printf '%s\\n' '$(OPT_DEFS)'\n", text=True).split()
    assert '#define EH_DUAL_HOST_ENABLE\n' in config
    assert '#define SERIAL_USART_FULL_DUPLEX\n' in config
    peer_guard = ('#define EH_DUAL_HOST_REQUIRE_PEER\n' in config
                  or '-DEH_DUAL_HOST_REQUIRE_PEER' in flags)
    pre = PRE + '\n' + next(l for l in hdr.splitlines() if l.startswith('#define EH_RESOLVE_DEBOUNCE_MS')) + '\n'
    prod = body(src, 'static void eh_dual_host_resolve_role(void)')
    if not options.baseline and peer_guard:
        pre += '#define EH_DUAL_HOST_REQUIRE_PEER\n'
        serial = (ROOT / 'platforms/chibios/drivers/serial_protocol.c').read_text()
        first = serial.index('static const uint8_t dual_host_announcement')
        last = serial.index('#endif', first)
        definitions = serial[first:last]
        declarations = ''.join(l.replace('#    define ', '#define ') + '\n' for l in src.splitlines()
                               if l.startswith('#    define EH_DUAL_HOST_ANNOUNCE_') or l.startswith('static uint32_t last_announcement'))
        prod = definitions + declarations + prod
    with tempfile.TemporaryDirectory(prefix='phenom-solo-usb-') as tmp:
        exe = Path(tmp) / 'probe'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined', '-x', 'c', '-', '-o', str(exe)], input=pre + prod + MAIN, text=True, check=True)
        print(f'{options.model}/rev1: shared peer guard {"on" if peer_guard and not options.baseline else "off"}', flush=True)
        return subprocess.run([str(exe)], timeout=5).returncode


if __name__ == '__main__':
    raise SystemExit(main())
