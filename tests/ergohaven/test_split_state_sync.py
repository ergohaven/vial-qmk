#!/usr/bin/env python3
"""Exercise Phenom and shared split settings owners through production QMK RPC.

Uses the QMK config generator and a host compiler. The UART link, clock and
EEPROM/sensor boundaries are simulated; physical timing is not certified.
"""
from pathlib import Path
import subprocess
import tempfile
import unittest

from split_sync_fixture import (
    ERG, PREAMBLE, SETTINGS_STORAGE, VARIANTS, compile_fixture, declarations,
    function, phenom_config, phenom_owner, settings_types, transport,
)


SHARED_PERIPHERALS = r'''
static void kb_settings_init(void) {}
static void keyboard_post_init_hid(void) {}
static uint32_t last_input_activity_elapsed(void) { return 0; }
static uint32_t get_led_rgb_timeout_ms(void) { return 0; }
static void housekeeping_task_ruen(void) {}
static void keyboard_post_init_user(void) {}
static void housekeeping_task_user(void) {}
'''

SCENARIOS = r'''
#define CHECK(condition, message) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s: %s (attempts=%u)\n", argv[2], message, attempts[channel]); \
    return 1; } } while (0)

static void tick(void) { now += 100; HOUSEKEEPING(); }

static void set_value(int channel, unsigned value) {
#ifdef FIXTURE_PHENOM
    if (channel == RPC_PHENOM_CONFIG) via_set_layout_options(raw_setting(value));
    else if (channel == RPC_PHENOM_LED_COLORS) memset(&desired_led, value, sizeof(desired_led));
    else memset(&desired_devices, value, sizeof(desired_devices));
#else
    if (channel == RPC_SYNC_LED_COLORS) memset(&desired_led, value, sizeof(desired_led));
#    ifdef EH_SYNC_POINTING_SETTINGS
    else if (channel == RPC_SYNC_POINTING_SETTINGS) desired_pointing.raw = value;
    else memset(&desired_devices, value, sizeof(desired_devices));
#    endif
#endif
}

static bool matches(int channel) {
#ifdef FIXTURE_PHENOM
    if (channel == RPC_PHENOM_CONFIG) return peer_raw == phenom_via_config.raw && peer_config.raw == phenom_via_config.raw;
    if (channel == RPC_PHENOM_LED_COLORS) return !memcmp(&desired_led, &peer_led, sizeof(peer_led));
#else
    if (channel == RPC_SYNC_LED_COLORS) return !memcmp(&desired_led, &peer_led, sizeof(peer_led));
#    ifdef EH_SYNC_POINTING_SETTINGS
    if (channel == RPC_SYNC_POINTING_SETTINGS) return desired_pointing.raw == peer_pointing.raw;
#    endif
#endif
    return !memcmp(&desired_devices, &peer_devices, sizeof(peer_devices));
}

static void erase_peer(void) {
#ifdef FIXTURE_PHENOM
    peer_raw = 0;
    peer_config.raw = 0;
    memset(legacy_request, 0, sizeof(legacy_request));
#endif
    memset(&peer_led, 0, sizeof(peer_led));
    memset(&peer_devices, 0, sizeof(peer_devices));
    peer_pointing.raw = 0;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    int channel;
#ifdef FIXTURE_PHENOM
    if (!strcmp(argv[1], "raw")) channel = RPC_PHENOM_CONFIG;
    else if (!strcmp(argv[1], "led")) channel = RPC_PHENOM_LED_COLORS;
    else if (!strcmp(argv[1], "devices")) channel = RPC_PHENOM_SPLIT_POINTING_SETTINGS;
#else
    if (!strcmp(argv[1], "led")) channel = RPC_SYNC_LED_COLORS;
#    ifdef EH_SYNC_POINTING_SETTINGS
    else if (!strcmp(argv[1], "pointing")) channel = RPC_SYNC_POINTING_SETTINGS;
    else if (!strcmp(argv[1], "devices")) channel = RPC_SYNC_SPLIT_POINTING_SETTINGS;
#    endif
#endif
    else return 2;

    set_value(channel, 1);
#ifdef FIXTURE_PHENOM
    injection_pending = !strcmp(argv[2], "initialization_order");
#endif
    BOOT();
#ifdef FIXTURE_PHENOM
    if (!strcmp(argv[2], "initialization_order")) {
        CHECK(!injection_pending && (!injected || phenom_via_config.raw == raw_setting(2)),
              "local init must not overwrite an accepted receive");
        CHECK(!injected, "local config must be initialized before receiver registration");
        uint32_t incoming = raw_setting(2);
        uint8_t ack = 0xff;
        CHECK(transaction_rpc_exec(channel, sizeof(incoming), &incoming, 1, &ack), "receiver is ready after initialization");
        CHECK(!ack && !peer_raw, "receiver queues but does not apply or ACK");
        apply_peer();
        CHECK(peer_raw == incoming && peer_config.raw == incoming, "ordinary receiver turn applies initial request");
        CHECK(phenom_via_config.raw == raw_setting(1) && local_raw == raw_setting(1), "peer apply does not overwrite master");
        CHECK(transaction_rpc_exec(channel, sizeof(incoming), &incoming, 1, &ack) && ack == 1, "applied request is acknowledged");
        return 0;
    }
#endif
    if (!strcmp(argv[2], "slave")) {
        master = false; tick(); CHECK(attempts[channel] == 0, "peripheral must not send");
        return 0;
    }
    if (!strcmp(argv[2], "throttle")) {
        now = 99; HOUSEKEEPING(); CHECK(attempts[channel] == 0, "100ms throttle");
    }

    unsigned expected = 0;
    if (!strcmp(argv[2], "peer_booting")) {
        slave_callback_t callback = split_transaction_table[channel].slave_callback;
        split_transaction_table[channel].slave_callback = NULL;
        tick(); apply_peer();
        CHECK(attempts[channel] == ++expected && !matches(channel), "transport success without ready receiver");
        split_transaction_table[channel].slave_callback = callback;
    }
    tick();
#ifdef FIXTURE_PHENOM
    CHECK(!matches(channel), "queue is not apply");
    CHECK(attempts[channel] == ++expected, "initial reconciliation request");
    apply_peer(); CHECK(matches(channel), "apply occurs on peer turn");
    tick(); CHECK(attempts[channel] == ++expected, "retry acknowledges initial reconciliation");
#else
    CHECK(attempts[channel] == ++expected && matches(channel), "initial reconciliation");
#endif

    if (!strcmp(argv[2], "edit")) {
        set_value(channel, 2); tick(); apply_peer();
        CHECK(matches(channel), "propagate setter change");
#ifdef FIXTURE_PHENOM
        tick();
#endif
    } else if (!strcmp(argv[2], "reconnect") || !strcmp(argv[2], "reconnect_booting")) {
        connected = false; tick(); CHECK(attempts[channel] == expected, "no disconnected send");
        erase_peer(); connected = true;
        if (!strcmp(argv[2], "reconnect_booting")) {
            slave_callback_t callback = split_transaction_table[channel].slave_callback;
            split_transaction_table[channel].slave_callback = NULL;
            tick(); apply_peer();
            CHECK(attempts[channel] == ++expected && !matches(channel), "booting peer has not applied settings");
            split_transaction_table[channel].slave_callback = callback;
        }
        tick(); apply_peer();
        CHECK(attempts[channel] == ++expected && matches(channel), "restore unchanged state on reconnect");
#ifdef FIXTURE_PHENOM
        tick(); CHECK(attempts[channel] == ++expected, "acknowledge after reconnect initialization");
#endif
    } else if (!strcmp(argv[2], "retry") || !strcmp(argv[2], "revert_after_failure")) {
        set_value(channel, 2);
        bool fail_after = !strcmp(argv[2], "revert_after_failure");
        fail_channel = channel;
        fail_stage = fail_after ? GET_RPC_RESP_DATA : PUT_RPC_INFO;
        tick(); apply_peer();
        CHECK(attempts[channel] == ++expected, "attempt changed state");
        CHECK(matches(channel) == fail_after, "only a delivered request can apply");
        if (fail_after) set_value(channel, 1);
        fail_stage = -1;
        tick(); apply_peer();
        CHECK(attempts[channel] == ++expected && matches(channel), "reconcile after failed RPC");
#ifdef FIXTURE_PHENOM
        tick(); CHECK(attempts[channel] == ++expected, "acknowledge the recovered state");
#endif
    }
    unsigned count = attempts[channel];
    for (int i = 0; i < 10; ++i) tick();
    CHECK(attempts[channel] == count, "suppress successfully synchronized state");
    return 0;
}
'''


def harness(variant, build_dir):
    if variant in VARIANTS:
        config = "#define FIXTURE_PHENOM\n" + phenom_config(variant, build_dir)
        owners = [phenom_owner(), "#define BOOT keyboard_post_init_user\n#define HOUSEKEEPING housekeeping_task_user"]
    else:
        # These feature combinations are generic shared-owner controls, not
        # stand-ins for a current board. Use QMK's default RPC buffer sizes.
        ids = ["RPC_SYNC_LED_COLORS"]
        names = ["synced_led_colors", "synced_led_colors_valid"]
        receivers = ["sync_led_colors_rpc"]
        features = ["#define EH_SYNC_LED_COLORS"]
        if variant == "shared-pointing":
            ids += ["RPC_SYNC_POINTING_SETTINGS", "RPC_SYNC_SPLIT_POINTING_SETTINGS"]
            names += ["synced_pointing_settings", "synced_pointing_settings_valid",
                      "synced_split_pointing_settings", "synced_split_pointing_settings_valid"]
            receivers += ["sync_pointing_settings_rpc", "sync_split_pointing_settings_rpc"]
            features.append("#define EH_SYNC_POINTING_SETTINGS")
        config = "\n".join([*features, "#define SPLIT_TRANSACTION_IDS_USER " + ", ".join(ids)])
        source = (ERG / "ergohaven_main.c").read_text()
        owners = [SHARED_PERIPHERALS, "static void apply_peer(void) {}", declarations(source, names),
                  *[function(source, name) for name in (*receivers, "keyboard_post_init_kb", "housekeeping_task_kb")],
                  "#define BOOT keyboard_post_init_kb\n#define HOUSEKEEPING housekeeping_task_kb"]
    return "\n".join([PREAMBLE, config, settings_types(), transport(), SETTINGS_STORAGE, *owners, SCENARIOS])


class SplitStateSyncTests(unittest.TestCase):
    def test_state_owners(self):
        cases = ("startup", "edit", "retry", "revert_after_failure", "reconnect", "slave", "throttle",
                 "peer_booting", "reconnect_booting", "initialization_order")
        with tempfile.TemporaryDirectory(prefix="split-state-") as tmp:
            build_dir = Path(tmp)
            for variant in (*VARIANTS, "shared-led", "shared-pointing"):
                executable = compile_fixture(variant, build_dir, harness(variant, build_dir))
                channels = (("led", "pointing", "devices") if variant == "shared-pointing" else
                            ("led",) if variant == "shared-led" else ("raw", "devices", "led"))
                for channel in channels:
                    for case in cases:
                        if case == "initialization_order" and channel != "raw":
                            continue
                        with self.subTest(variant=variant, channel=channel, case=case):
                            result = subprocess.run([executable, channel, case], capture_output=True, text=True)
                            self.assertEqual(result.returncode, 0, result.stderr)
                            print(f"{variant}: {channel}: {case}: PASS", flush=True)


if __name__ == "__main__":
    unittest.main(verbosity=2)
