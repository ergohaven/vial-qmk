#!/usr/bin/env python3
"""Run the production QMK housekeeping dispatch over the integrated LVGL fixture."""
import sys
import test_phenom_qp_refresh as fixture


def body(path, signature):
    text = (fixture.prod.ROOT / path).read_text()
    start = text.index(signature + ' {')
    return text[start:text.index('\n}', start) + 2]


src = fixture.prod.C
start = src.index('static void turn(void) {')
end = src.index('static void drain(', start)
fixture.prod.C = src[:start] + r'''
static void housekeeping_task_modules(void) {}
static void housekeeping_task_user(void) {
 phenom_lcd_task(t,100,timeout,0,12,"MAIN",true,true,t-activity);
}
static unsigned last_input_activity_elapsed(void) {return 0;}
static unsigned get_led_rgb_timeout_ms(void) {return 0;}
static void housekeeping_task_ruen(void) {}
''' + body('keyboards/ergohaven/ergohaven_main.c', 'void housekeeping_task_kb(void)') + '\n' + body('quantum/keyboard.c','void housekeeping_task(void)') + r'''
static void turn(void) {
 unsigned start=strips;
 housekeeping_task();
 if (strips-start>1) fprintf(stderr,"outer turn sent %u LCD windows\n",strips-start);
 assert(strips-start<=1);
 assert(scans==strips && !on_bus);
}
''' + src[end:]


def run(command, *args, **kwargs):
    if command[0] == 'gcc' and str(fixture.modes.scenes / 'bridge.c') in command:
        extra = []
        if '--single' in sys.argv:
            flags = (fixture.modes.scenes / 'rules.mk').read_text()
            if '-DSM62_SINGLE_USER_HOUSEKEEPING' not in flags.split():
                raise SystemExit('single dispatch not in effective Phenom rules')
            extra.append('-DSM62_SINGLE_USER_HOUSEKEEPING')
        command = [*command, *extra]
    return fixture.run(command, *args, **kwargs)


if __name__ == '__main__':
    if '--qp' not in sys.argv:
        raise SystemExit('requires the integrated QP path')
    fixture.prod.subprocess.run = run
    sys.exit(fixture.prod.main())
