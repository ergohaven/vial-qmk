#!/usr/bin/env python3
"""Production quadrature init/read ownership, only GPIO/event boundaries replaced."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
ROOT = Path(__file__).resolve().parents[2]
class Ownership(unittest.TestCase):
    def test_owner_blocks_init_and_reads(self):
        source = (ROOT/'drivers/encoder/encoder_quadrature.c').read_text()
        source = '\n'.join(l for l in source.splitlines() if not l.startswith('#include'))
        # Strong board hook linked separately; production weak default is retained.
        pre = '''#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define NUM_ENCODERS 1
#define NUM_ENCODERS_MAX_PER_SIDE 1
#define ENCODER_A_PINS {24}
#define ENCODER_B_PINS {23}
#define NO_PIN 255
typedef uint8_t pin_t;
static int touches;
static void gpio_set_pin_input_high(pin_t p) {(void)p; touches++;}
static bool gpio_read_pin(pin_t p) {(void)p; touches++; return true;}
static void wait_us(int n) {(void)n;}
static void encoder_queue_event(uint8_t i, bool d) {(void)i; (void)d;}
'''
        main = '''
#include <stdio.h>
extern bool allowed;
int main(void) {
 allowed=false; encoder_driver_init(); encoder_driver_task();
 if(touches) {fputs("FAIL: LCD-owned encoder touched GPIO during init/read\\n",stderr); return 1;}
 allowed=true; encoder_driver_init(); encoder_driver_task();
 if(touches!=6) {fprintf(stderr,"FAIL: ordinary encoder touches %d != 6\\n",touches); return 1;}
 puts("PASS: ownership blocks init/read; ordinary encoder preserved"); return 0;
}
'''
        with tempfile.TemporaryDirectory() as d:
            p=Path(d); (p/'test.c').write_text(pre+source+main)
            (p/'hook.c').write_text('#include <stdbool.h>\n#include <stdint.h>\nbool allowed;\nbool encoder_quadrature_pins_available(uint8_t index) {(void)index; return allowed;}\n')
            subprocess.run([os.getenv('CC','gcc'),'-std=c11','-Wall','-Wextra','-Werror',str(p/'test.c'),str(p/'hook.c'),'-o',str(p/'test')],check=True)
            subprocess.run([str(p/'test')],check=True)
if __name__=='__main__': unittest.main()
