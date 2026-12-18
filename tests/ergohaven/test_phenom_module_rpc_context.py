#!/usr/bin/env python3
"""Actual registered module callback must defer every flash operation to mainloop.

Native transport/flash boundaries only; compile the production runtime, module and
journal, not a replacement mailbox. Run via the ordinary agent-storage wrapper.
This regression is intentionally written before the deferred-callback repair.
"""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_phenom_lcd_wire import PRE, ROOT

MAIN = r'''
static void receive(const uint8_t values[8], uint8_t *out) {
    *out=0;
    in_module_callback=true;
    dispatch(RPC_PHENOM_MODULE_SETTINGS,8,values,1,out);
    in_module_callback=false;
}
static uint8_t replacement[8];
static void replace_during_io(void) {
    uint8_t out=1;
    receive(replacement,&out);
    assert(!out);
}
static void fail_commit_readback(void) {fail_read=true;}
int main(void) {
    memset(flash,255,sizeof(flash));
    master=false;
    phenom_lcd_runtime_init();
    assert(registered[RPC_PHENOM_MODULE_SETTINGS]);
    uint8_t a[8]={4,0,50,50,10,10,0,0};
    uint8_t b[8]={4,3,50,50,10,10,0,0};
    uint8_t out=0, observed[8];
    unsigned before_reads=reads, before_writes=writes;
    receive(a,&out);
    assert(!out && reads==before_reads && writes==before_writes);
    assert(phenom_module_snapshot(observed) && observed[0]==0);
    // A bounded retry before mainloop must not claim RAM-only success.
    receive(a,&out); assert(!out);
    // Latest validated proposal wins before a mainloop persistence opportunity.
    receive(b,&out); assert(!out);
    phenom_lcd_runtime_task();
    assert(writes>before_writes);
    assert(phenom_module_snapshot(observed) && !memcmp(observed,b,8));
    before_reads=reads; before_writes=writes;
    receive(b,&out); assert(out==1);
    assert(reads==before_reads && writes==before_writes);
    // An older request cannot borrow the newer request's durable ACK.
    receive(a,&out); assert(!out);
    fail_program=true;
    phenom_lcd_runtime_task();
    before_reads=reads; before_writes=writes;
    phenom_lcd_runtime_task(); phenom_lcd_runtime_task();
    assert(reads==before_reads && writes==before_writes); // no automatic failed-write loop
    receive(a,&out); assert(!out);
    phenom_lcd_runtime_task(); // repeated explicit retry still fails closed
    receive(a,&out); assert(!out);
    assert(phenom_module_snapshot(observed) && !memcmp(observed,b,8));
    fail_program=false;
    phenom_lcd_runtime_task();
    receive(a,&out); assert(out==1);
    assert(phenom_module_snapshot(observed) && !memcmp(observed,a,8));
    // Invalid packets cannot replace a valid pending proposal or gain an ACK.
    receive(b,&out); assert(!out);
    a[0]=5; receive(a,&out); assert(!out);
    phenom_lcd_runtime_task();
    receive(b,&out); assert(out==1);
    // An in-flight old completion must not publish success for a newer proposal.
    a[0]=4;
    receive(a,&out); assert(!out);
    memcpy(replacement,b,8); io_hook=replace_during_io;
    phenom_lcd_runtime_task();
    receive(b,&out); assert(!out);
    phenom_lcd_runtime_task(); receive(b,&out); assert(out==1);
    // Even returning to a formerly durable value invalidates that stale ACK.
    receive(a,&out); assert(!out);
    memcpy(replacement,b,8); io_hook=replace_during_io;
    phenom_lcd_runtime_task();
    receive(b,&out); assert(!out);
    phenom_lcd_runtime_task(); receive(b,&out); assert(out==1);
    // New work received during a failed attempt survives, without auto retry.
    receive(a,&out); assert(!out); fail_program=true;
    memcpy(replacement,b,8); io_hook=replace_during_io;
    phenom_lcd_runtime_task(); fail_program=false;
    phenom_lcd_runtime_task(); receive(b,&out); assert(out==1);
    // A committed record with unreadable verification is never ACKed as certain.
    receive(a,&out); assert(!out);
    program_hook=fail_commit_readback; programs_until_hook=2;
    phenom_lcd_runtime_task();
    assert(!phenom_module_snapshot(observed));
    receive(a,&out); assert(!out);
    before_writes=writes;
    phenom_lcd_runtime_task(); assert(writes==before_writes);
    receive(a,&out); assert(!out);
    fail_read=false; phenom_module_init();
    phenom_lcd_runtime_task(); receive(a,&out); assert(out==1);
    // Disconnect/reconnect cannot create a new flash mutation without a request.
    connected=false; before_writes=writes; phenom_lcd_runtime_task();
    connected=true; phenom_lcd_runtime_task(); assert(writes==before_writes);
    puts("PASS: production module RPC has zero flash access; mainloop durable matching ACK, coalescing, interleavings, uncertainty and explicit failure retry");
}
'''


class ModuleRpcContext(unittest.TestCase):
    def test_actual_registered_callback_defers_all_flash(self):
        module=(ROOT/'tests/ergohaven/phenom_module_native.c').read_text().split('static unsigned attempts;')[0]
        # These are the existing native NOR boundaries, with a context oracle.
        # A READ is prohibited too: equal-value journal scans caused the same
        # transport stack overflow even without erase/program activity.
        module=module.replace('static unsigned writes;', 'static unsigned writes, reads;\nstatic bool in_module_callback;\nstatic void (*io_hook)(void), (*program_hook)(void);\nstatic unsigned programs_until_hook;')
        module=module.replace('if(fail_read ||', 'if(io_hook){void (*hook)(void)=io_hook;io_hook=0;hook();}reads++;if(fail_read ||')
        module=module.replace('flash[off+i]&=b[i];return true;', 'flash[off+i]&=b[i];if(program_hook && !--programs_until_hook){void (*hook)(void)=program_hook;program_hook=0;hook();}return true;')
        module=module.replace('(void)ctx;', '(void)ctx;assert(!split_locked && "flash must run outside split mutex");assert(!in_module_callback && "module RPC must not enter flash/journal context");')
        glue=(ROOT/'keyboards/ergohaven/src/phenom_lcd_diagnostics.c').read_text()+'\n'+(ROOT/'keyboards/ergohaven/src/phenom_lcd_runtime.c').read_text()
        glue='\n'.join(line for line in glue.splitlines() if not line.startswith('#include'))
        eh=(ROOT/'keyboards/ergohaven/src/eh_split_sync.h').read_text()
        eh='\n'.join(line for line in eh.splitlines() if not line.startswith('#'))
        with tempfile.TemporaryDirectory() as directory:
            output=Path(directory)
            source=output/'rpc-context.c'
            source.write_text(PRE+module+eh+glue+MAIN)
            subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror',
                            '-Wno-unused-function','-Wno-misleading-indentation',
                            '-I'+str(ROOT/'keyboards/ergohaven/src'),str(source),
                            str(ROOT/'keyboards/ergohaven/src/phenom_module.c'),
                            str(ROOT/'keyboards/ergohaven/src/phenom_module_storage.c'),
                            '-o',str(output/'rpc-context')],check=True)
            subprocess.run([str(output/'rpc-context')],check=True)


if __name__=='__main__':
    unittest.main()
