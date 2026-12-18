#!/usr/bin/env python3
"""Exercise the production target transaction with instrumented UART and mutex."""
import os
from pathlib import Path
import subprocess as sp
import tempfile

root = Path(__file__).resolve().parents[2]
p = root/'platforms/chibios/drivers/serial_protocol.c'
source = p.read_text()
source = '\n'.join(line for line in source.splitlines() if not line.startswith('#include '))
pre = r'''
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#define PHENOM_SPLIT_TARGET_UNLOCKED_UART
#define NUM_TOTAL_TRANSACTIONS 3
#define THD_WORKING_AREA(n,s) char n[s]
#define THD_FUNCTION(n,a) void n(void *a)
#define HIGHPRIO 1
#define unlikely(x) (x)
#define serial_dprintf(...) ((void)0)
static void chRegSetThreadName(const char *s) {(void)s;}
#define chThdCreateStatic(...) ((void)waSlaveThread)
static void serial_transport_driver_slave_init(void) {}
static void serial_transport_driver_master_init(void) {}
static void serial_transport_driver_clear(void) {}
typedef struct { uint8_t bytes[64]; } split_shared_memory_t;
static split_shared_memory_t storage;
static split_shared_memory_t *const split_shmem=&storage;
typedef void (*callback_t)(uint8_t,const void*,uint8_t,void*);
typedef struct {uint8_t initiator2target_buffer_size; uint16_t initiator2target_offset; uint8_t target2initiator_buffer_size; uint16_t target2initiator_offset; callback_t slave_callback;} split_transaction_desc_t;
static split_transaction_desc_t split_transaction_table[NUM_TOTAL_TRANSACTIONS];
#define split_trans_initiator2target_buffer(t) (split_shmem->bytes+(t)->initiator2target_offset)
#define split_trans_target2initiator_buffer(t) (split_shmem->bytes+(t)->target2initiator_offset)
static bool held;
static unsigned locks, unlocks, tx, rx, calls, fail_send, next_id;
static bool fail_read;
static void split_shared_memory_lock(void) {assert(!held);held=true;++locks;}
static void split_shared_memory_unlock(void) {assert(held);held=false;++unlocks;}
static void release(bool *unused) {(void)unused;split_shared_memory_unlock();}
#define split_shared_memory_lock_autounlock() split_shared_memory_lock(); bool token __attribute__((cleanup(release),unused)) = true
static bool serial_transport_receive_blocking(void *dst,size_t n) {
 assert(!held && n==1);*(uint8_t*)dst=next_id;return true;
}
static bool serial_transport_receive(void *dst,size_t n) {
 ++rx; assert(!held && "UART receive owns split mutex"); assert(n==3);
 memcpy(dst,"abc",fail_read?1:n);return !fail_read;
}
static bool serial_transport_send(const void *src,size_t n) {
 ++tx; assert(!held && "UART send owns split mutex");
 if(tx==1) assert(n==1 && *(const uint8_t*)src==(next_id^NUM_TOTAL_TRANSACTIONS));
 else { assert(n==2); storage.bytes[16]='X'; assert(!memcmp(src,next_id==1?"OK":"XY",2)); }
 return tx!=fail_send;
}
static void cb(uint8_t n,const void *in,uint8_t m,void *out) {
 assert(held && n==3 && m==3 && in==storage.bytes+8 && out==storage.bytes+16);
 assert(!memcmp(in,"abc",3));memcpy(out,"OK",2);++calls;
}
'''
main = r'''
static void setup(unsigned id) {
 assert(!held && locks==unlocks); next_id=id;tx=rx=calls=fail_send=0;fail_read=false;
 memset(&storage,0,sizeof(storage));memcpy(storage.bytes+8,"old",3);memcpy(storage.bytes+16,"XY",2);
}
int main(void) {
 split_transaction_table[0]=(split_transaction_desc_t){0,0,2,16,0};
 split_transaction_table[1]=(split_transaction_desc_t){3,8,2,16,cb};
 split_transaction_table[2]=(split_transaction_desc_t){3,63,0,0,0};
 setup(0);assert(react_to_transaction() && tx==2 && !rx && !calls);
 setup(1);assert(react_to_transaction() && tx==2 && rx==1 && calls==1);
 setup(1);fail_send=1;assert(!react_to_transaction() && tx==1 && !rx && !calls);
 setup(1);fail_read=true;assert(!react_to_transaction() && tx==1 && rx==1 && !calls && !memcmp(storage.bytes+8,"old",3));
 setup(1);fail_send=2;assert(!react_to_transaction() && tx==2 && calls==1);
 setup(2);assert(!react_to_transaction() && !tx && !rx && !calls);
 setup(255);assert(!react_to_transaction() && !tx && !rx && !calls);
 setup(1);assert(react_to_transaction() && tx==2 && calls==1);
 assert(!held && locks==unlocks);
 puts("PASS target handshake/RX/TX unlocked; callback and copies synchronized, wire snapshot stable, partial receive discarded, faults and retry");
}
'''
with tempfile.TemporaryDirectory(dir=os.environ['TMPDIR']) as d:
    c=Path(d)/'test.c'; exe=Path(d)/'uart-lock'; c.write_text(pre+source+main)
    sp.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-Wno-unused-function','-O1','-fsanitize=undefined','-fno-sanitize-recover=all',str(c),'-o',str(exe)],check=True)
    sp.run([str(exe)],check=True)
