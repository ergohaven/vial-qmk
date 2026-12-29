#!/usr/bin/env python3
"""Probe Phenom's production pointing-settings RPC through its four wire stages.

Requires the QMK config generator and a C11 host compiler (CC, default gcc).
Only the UART link, clock and hardware/storage boundaries are simulated.
"""
from pathlib import Path
import subprocess
import tempfile
import unittest

from split_sync_fixture import (
    PREAMBLE, SETTINGS_STORAGE, VARIANTS, compile_fixture, phenom_config,
    phenom_owner, settings_types, transport,
)


SCENARIOS = r'''
#define CHECK(condition, message) do { if (!(condition)) { \
    fprintf(stderr, "FAIL: %s (master_axis=%u peer_axis=%u cache_valid=%d attempts=%u)\n", \
            message, desired_devices.axis[1], peer_devices.axis[1], phenom_synced_devices_valid, \
            attempts[RPC_PHENOM_SPLIT_POINTING_SETTINGS]); \
    return 1; } } while (0)
static void tick(void) { now += 100; housekeeping_task_user(); }
static void set_devices(uint8_t axis, uint8_t dpi) {
    for (unsigned i = 0; i < SPLIT_POINTING_DEVICE_COUNT; ++i) {
        desired_devices.axis[i] = axis; desired_devices.dpi_idx[i] = dpi;
    }
}
static bool matches(void) {
    return !memcmp(&desired_devices, &peer_devices, sizeof(peer_devices));
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int channel = RPC_PHENOM_SPLIT_POINTING_SETTINGS;
    keyboard_post_init_user();
    set_devices(1, 3);
    if (!strcmp(argv[1], "unregistered_response") || !strcmp(argv[1], "invalid_checksum_response")) {
        uint8_t response = 0xff;
        if (!strcmp(argv[1], "invalid_checksum_response")) corrupt_info = true;
        else split_transaction_table[channel].slave_callback = NULL;
        memset(peer_memory.rpc_s2m_buffer, 1, sizeof(peer_memory.rpc_s2m_buffer));
        CHECK(transaction_rpc_exec(channel, sizeof(desired_devices), &desired_devices, 1, &response),
              "transport succeeds without callback");
        CHECK(response == 0, "unexecuted callback must not return a stale acknowledgement");
        apply_peer(); CHECK(!matches(), "unexecuted callback must not queue a settings write");
        return 0;
    }
    if (!strcmp(argv[1], "peer_booting")) {
        slave_callback_t receive = split_transaction_table[channel].slave_callback;
        split_transaction_table[channel].slave_callback = NULL;
        tick(); apply_peer();
        CHECK(attempts[channel] == 1 && !matches() && !phenom_synced_devices_valid,
              "unregistered receiver cannot apply or acknowledge settings");
        split_transaction_table[channel].slave_callback = receive;
        tick(); apply_peer();
        CHECK(attempts[channel] == 2 && matches(), "retry when receiver becomes ready");
        tick(); CHECK(attempts[channel] == 3 && phenom_synced_devices_valid, "ACK after peer apply");
    } else if (!strcmp(argv[1], "slave")) {
        master = false; tick();
        CHECK(attempts[channel] == 0, "slave must not initiate RPC");
    } else if (!strcmp(argv[1], "throttle")) {
        now = 99; housekeeping_task_user();
        CHECK(attempts[channel] == 0, "do not sync before 100 ms");
        now = 100; housekeeping_task_user();
        CHECK(attempts[channel] == 1, "sync at 100 ms");
        apply_peer();
        set_devices(2, 5); now = 199; housekeeping_task_user();
        CHECK(attempts[channel] == 1, "throttle changed settings");
        now = 200; housekeeping_task_user(); apply_peer();
        CHECK(attempts[channel] == 2 && matches(), "next allowed sync");
    } else {
        tick(); CHECK(attempts[channel] == 1 && !matches() && !phenom_synced_devices_valid, "enqueue is not an ACK");
        apply_peer(); CHECK(matches(), "peer mainloop applies A");
        tick(); CHECK(attempts[channel] == 2 && phenom_synced_devices_valid, "retry acknowledges applied A");
        if (!strcmp(argv[1], "startup")) {
            for (int i = 0; i < 10; ++i) tick();
            CHECK(attempts[channel] == 2, "suppress unchanged settings");
        } else if (!strcmp(argv[1], "deferred")) {
            tick(); CHECK(attempts[channel] == 2, "suppress after matching ACK");
            set_devices(2, 5); fail_channel = channel; fail_stage = GET_RPC_RESP_DATA;
            tick(); apply_peer();
            CHECK(peer_devices.axis[1] == 2 && !phenom_synced_devices_valid, "peer can apply despite failed reply");
            set_devices(1, 3); fail_stage = -1;
            tick(); apply_peer(); tick();
            CHECK(attempts[channel] == 5 && phenom_synced_devices_valid && matches(), "restore A after indeterminate B");
            tick(); CHECK(attempts[channel] == 5, "suppress after corrective ACK");
        } else if (!strcmp(argv[1], "reconnect")) {
            connected = false; tick();
            CHECK(attempts[channel] == 2, "no send while disconnected");
            CHECK(!phenom_synced_devices_valid, "invalidate on observed disconnect");
            memset(&peer_devices, 0, sizeof(peer_devices));
            memset(legacy_request, 0, sizeof(legacy_request));
            connected = true; tick(); apply_peer();
            CHECK(attempts[channel] == 3 && matches(), "resend on reconnect");
            tick(); CHECK(attempts[channel] == 4 && phenom_synced_devices_valid, "ACK after reconnect apply");
        } else if (!strcmp(argv[1], "revert_after_final_failure")) {
            set_devices(2, 5); tick(); apply_peer();
            fail_channel = channel;
            fail_stage = GET_RPC_RESP_DATA; tick();
            CHECK(peer_devices.axis[1] == 2 && peer_devices.dpi_idx[1] == 5, "peer applied B before failure");
            CHECK(peer_memory.rpc_s2m_buffer[0] == 1 && !phenom_synced_devices_valid, "applied ACK was lost");
            CHECK(!memcmp(&phenom_synced_devices.axis, "\1\1\1\1", 4), "old cache remains A");
            CHECK(connected, "ordinary transport remains connected");
            set_devices(1, 3); fail_stage = -1;
            tick(); apply_peer();
            for (int i = 0; i < 10; ++i) tick();
            CHECK(matches(), "restore A after indeterminate failure");
            CHECK(attempts[channel] == 6 && phenom_synced_devices_valid, "corrective resend and ACK, then suppression");
        } else if (!strncmp(argv[1], "retry_", 6)) {
            const int stages[] = {PUT_RPC_INFO, PUT_RPC_REQ_DATA, EXECUTE_RPC, GET_RPC_RESP_DATA};
            unsigned stage = atoi(argv[1] + 6);
            CHECK(stage < sizeof(stages) / sizeof(stages[0]), "valid failure stage");
            set_devices(2, 5); fail_channel = channel; fail_stage = stages[stage]; tick();
            CHECK(attempts[channel] == 3, "attempt B");
            apply_peer();
            bool delivered = fail_stage == GET_RPC_RESP_DATA;
            CHECK(matches() == delivered && !phenom_synced_devices_valid, "only delivered requests can apply; no failed transfer can ACK");
            fail_stage = -1; tick(); apply_peer();
            CHECK(attempts[channel] == 4 && matches(), "retry B after error");
            if (!delivered) tick();  // A pre-delivery failure needs an additional ACK turn.
            CHECK(phenom_synced_devices_valid, "successful retry reaches applied ACK");
            tick(); CHECK(attempts[channel] == (delivered ? 4u : 5u), "suppress after successful retry");
        } else return 2;
    }
    return 0;
}
'''


class SettingsSyncTests(unittest.TestCase):
    def test_production_sync(self):
        cases = ("startup", "slave", "throttle", "reconnect", "deferred",
                 "revert_after_final_failure", "retry_0", "retry_1", "retry_2", "retry_3",
                 "unregistered_response", "invalid_checksum_response", "peer_booting")
        with tempfile.TemporaryDirectory(prefix="phenom-sync-") as tmp:
            build_dir = Path(tmp)
            for variant in VARIANTS:
                body = "\n".join([PREAMBLE, "#define FIXTURE_PHENOM", phenom_config(variant, build_dir),
                                  settings_types(), transport(), SETTINGS_STORAGE, phenom_owner(), SCENARIOS])
                executable = compile_fixture(variant, build_dir, body)
                for case in cases:
                    with self.subTest(variant=variant, case=case):
                        result = subprocess.run([executable, case], capture_output=True, text=True)
                        self.assertEqual(result.returncode, 0, result.stderr)
                        print(f"{variant}: {case}: PASS", flush=True)


if __name__ == "__main__":
    unittest.main(verbosity=2)
