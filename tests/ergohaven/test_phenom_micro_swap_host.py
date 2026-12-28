#!/usr/bin/env python3
"""Exercise Phenom Micro Swap Host against its real deferred VIA mailbox."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
OWNER = ROOT / 'keyboards/ergohaven/src/eh_dual_host.c'
BOARD = sys.argv[1] if len(sys.argv) > 1 else 'phenom_micro'
assert BOARD in ('phenom', 'phenom_mini', 'phenom_micro')
BOARD_PATH = ROOT / f'keyboards/ergohaven/{BOARD}/rev1'

def function(src, signature):
    start = src.index(signature)
    opening = src.index('{', start)
    level = 1
    end = opening + 1
    while level:
        level += (src[end] == '{') - (src[end] == '}')
        end += 1
    return src[start:end]

sender = OWNER.read_text()
receiver_path = OWNER.parent / 'phenom_pointing.c'
receiver = (receiver_path if receiver_path.exists() else BOARD_PATH / 'pointing.c').read_text()
config = (BOARD_PATH / 'config.h').read_text().splitlines()
header = (OWNER.parent / 'eh_dual_host.h').read_text().splitlines()
deferred = '/* Legacy split settings mailbox' in receiver
start_receiver = '/* Legacy split settings mailbox' if deferred else 'static void phenom_sync_config_rpc('
receiver = receiver[receiver.index(start_receiver):receiver.index('void keyboard_post_init_user(void)')]
flags = '\n'.join(line for line in config if line.startswith('#define EH_DUAL_HOST_DEFERRED_CONFIG'))
constants = '\n'.join(line for line in header if line.startswith(('#define EH_DUAL_HOST_PREF_BIT ', '#define EH_DUAL_HOST_PREF_MASK ', '#define EH_DUAL_HOST_PREF_LEFT ', '#define EH_DUAL_HOST_PREF_RIGHT ')))
sync = function((OWNER.parent / 'eh_split_sync.h').read_text(), 'static inline bool eh_sync_settings(')
ack = function((OWNER.parent / 'eh_split_sync.h').read_text(), 'static inline void eh_sync_settings_ack(')
start = sender.index('\nstatic void eh_dual_host_perform_swap(void)')
helper_sig = 'static bool eh_dual_host_sync_layout_options('
helpers = function(sender, helper_sig) if helper_sig in sender else ''
prod = '\n'.join(function(sender, sig) for sig in ('static uint8_t eh_dual_host_pref_read(', 'static void eh_dual_host_pref_write('))
prod += '\n' + helpers + '\n' + function(sender[start:], 'static void eh_dual_host_perform_swap(')

pre = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define dprintln(...) ((void)0)
#define EH_DUAL_HOST_CONFIG_RPC 7
#define RPC_DUAL_HOST_RESET 8
#define BASE_RAW 0x80444494u
static uint32_t flash[2];
static unsigned master_side, executing_on, reset_calls, demotions, config_calls, writes, reads, scans_to_delay;
static bool held, online=true, allow_housekeeping=true, corrupt_ack, saw_commit_ack;
typedef struct { uint8_t b[40]; } kb_settings_split_pointing_t;
typedef struct { uint8_t b[24]; } kb_settings_led_colors_t;
static bool phenom_applied_devices_valid=true;
static bool transaction_rpc_exec(int8_t id,uint8_t len,const void *in,uint8_t olen,void *out);
static void split_shared_memory_lock(void) {assert(!held);held=true;}
static void split_shared_memory_unlock(void) {assert(held);held=false;}
static uint32_t phenom_upgrade_raw(uint32_t r) {return r;}
static uint32_t via_get_layout_options(void) {assert(!held);++reads;return flash[executing_on];}
static void via_set_layout_options(uint32_t v) {assert(!held);++writes;flash[executing_on]=v;}
static void via_set_layout_options_kb(uint32_t v) {assert(!held && flash[executing_on]==v);}
static void set_split_pointing_settings(kb_settings_split_pointing_t v) {(void)v;}
static void set_settings_led_colors(kb_settings_led_colors_t v) {(void)v;}
static bool is_keyboard_left(void) {return master_side==0;}
static bool is_transport_connected(void) {return online;}
static void clear_keyboard(void) {}
static void wait_ms(unsigned ms);
static bool eh_dual_host_push_keymap(void) {return true;}
static void eh_dual_host_become_slave(void) {assert(saw_commit_ack);++demotions;}
static void mcu_reset(void) {assert(false && "fixture must never need the reset-ACK fallback");}
'''
body = r'''
static void peer_turn(void) {
    executing_on=master_side^1u;
#ifdef TEST_DEFERRED
    phenom_legacy_sync_task();
#endif
    executing_on=master_side;
}
static void wait_ms(unsigned ms) {
    (void)ms;
    if (!allow_housekeeping) return;
    if (scans_to_delay) {--scans_to_delay;return;}
    peer_turn();
}
static bool transaction_rpc_exec(int8_t id,uint8_t len,const void *in,uint8_t olen,void *out) {
    assert(executing_on==master_side);
    if (id==EH_DUAL_HOST_CONFIG_RPC) {
        ++config_calls;
        split_shared_memory_lock();
        phenom_sync_config_rpc(len,in,olen,out);
        split_shared_memory_unlock();
        if (corrupt_ack) *(uint8_t*)out=0;
        if (*(uint8_t*)out==1 && (*(const uint32_t*)in & EH_DUAL_HOST_PREF_MASK) == (master_side==0 ? EH_DUAL_HOST_PREF_MASK : 0)) {
            assert(flash[master_side^1u]==*(const uint32_t*)in);
            saw_commit_ack=true;
        }
        return true;
    }
    assert(id==RPC_DUAL_HOST_RESET && len==0 && in==NULL && olen==1 && saw_commit_ack);
    ++reset_calls; *(uint8_t*)out=1;return true;
}
static void roles(unsigned side) {
    master_side=executing_on=side;
    reset_calls=demotions=config_calls=writes=reads=0;
    saw_commit_ack=false;
#ifdef TEST_DEFERRED
    memset(legacy_request,0,sizeof(legacy_request));
#endif
}
int main(void) {
    roles(1);
    flash[0]=flash[1]=BASE_RAW;
    // Startup settings sync already applied a left preference. A legacy
    // immediate-ACK sender can hand off right -> left in this state.
    uint8_t ack=0;
    assert(transaction_rpc_exec(EH_DUAL_HOST_CONFIG_RPC,4,&flash[1],1,&ack) && ack==0);
    peer_turn();
    eh_dual_host_perform_swap();
    assert(reset_calls==1 && demotions==1);

    roles(0);
    scans_to_delay=2; // The peer does not service its mailbox immediately.
    eh_dual_host_perform_swap();
    assert(reset_calls==1 && demotions==1 && "left -> right must wait for the receiver's post-persistence ACK");
    assert(config_calls>=2 && flash[0]==(BASE_RAW|EH_DUAL_HOST_PREF_MASK) && flash[1]==flash[0]);

    roles(1);
    eh_dual_host_perform_swap();
    assert(reset_calls==1 && demotions==1 && flash[0]==BASE_RAW && flash[1]==BASE_RAW);

    roles(0); allow_housekeeping=false;
    eh_dual_host_perform_swap();
    assert(!reset_calls && !demotions && !saw_commit_ack && config_calls<16);
    peer_turn(); // A pending failed commit cannot win over a newer rollback.
    assert(flash[0]==BASE_RAW && flash[1]==BASE_RAW);

    roles(0); allow_housekeeping=true;corrupt_ack=true;
    eh_dual_host_perform_swap();
    assert(!reset_calls && !demotions && config_calls<16);
    assert(flash[0]==BASE_RAW && flash[1]==BASE_RAW);
    puts("PASS Phenom Swap Host: both directions, deferred ACK after persistence, bounded abort and rollback on a lost ACK");
}
'''
with tempfile.TemporaryDirectory(prefix='phenom-micro-swap-') as name:
    path = Path(name)
    c = path / 'swap.c'
    c.write_text(('#define TEST_DEFERRED\n' if deferred else '') + flags + '\n' + constants + pre + sync + '\n' + ack + '\n' + receiver + '\n' + prod + body)
    executable = path / 'swap'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-fsanitize=undefined',str(c),'-o',str(executable)], check=True)
    subprocess.run([str(executable)], timeout=5, check=True)
