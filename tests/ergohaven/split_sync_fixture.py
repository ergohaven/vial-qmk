"""Host boundary shared by the two split-settings reconciliation probes."""
import os
from pathlib import Path
import re
import shlex
import subprocess

ROOT = Path(__file__).resolve().parents[2]
ERG = ROOT / "keyboards/ergohaven"
SPLIT = ROOT / "quantum/split_common"
VARIANTS = ("phenom", "phenom_mini", "phenom_micro")
PHENOM = ERG / "src/phenom_pointing.c"


def function(source, name):
    match = re.search(r"^(?:static )?(?:inline )?(?:void|bool|uint32_t) " + name + r"\([^\n]*\) \{", source, re.M)
    if match is None:
        raise ValueError(f"Missing production function: {name}")
    end, depth = match.end(), 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


def type_definition(source, kind, name):
    start = r"typedef " + kind + r"(?: _\w+)? \{"
    return re.search(start + r"(?:(?!" + start + r").)*?\} " + name + r";", source, re.S).group()


def declarations(source, names):
    lines = re.findall(r"^static [^;\n]+;", source, re.M)
    return "\n".join(next(line for line in lines if re.search(r"\b" + name + r"\b\s*(?:=|;)", line))
                     for name in names)


def compile_fixture(variant, build_dir, body):
    source = build_dir / f"{variant}.c"
    executable = build_dir / variant
    source.write_text(body)
    subprocess.run(shlex.split(os.environ.get("CC", "gcc")) + [
        "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
        "-Wno-unused-function", "-fsanitize=undefined", "-fno-sanitize-recover=all",
        "-I", str(ROOT / "quantum"), str(ROOT / "quantum/crc.c"), str(source), "-o", str(executable),
    ], cwd=ROOT, check=True)
    return executable


def phenom_config(variant, build_dir):
    generated = build_dir / f"{variant}_info_config.h"
    subprocess.run(shlex.split(os.environ.get("QMK_BIN", "qmk")) + [
        "generate-config-h", "--quiet", "--keyboard", f"ergohaven/{variant}/rev1",
        "--output", str(generated),
    ], cwd=ROOT, check=True)
    # Match the firmware's config stack. Rule-selected flags below are the ones
    # that affect the production transaction IDs; no ARM or sensor build is needed.
    return "\n".join([
        "#define ENCODER_ENABLE", "#define RGBLIGHT_ENABLE", "#define POINTING_DEVICE_ENABLE",
        *(f'#include "{path}"' for path in (
            ERG / "config.h", ERG / variant / "rev1/config.h", generated,
            ERG / variant / "keymaps/v1/config.h",
        )),
        '#if !defined(EH_KEYBOARD_SPLIT_POINTING_V2) || !defined(EH_SPLIT_POINTING_INVERT_AXES)',
        '#error Expected the Phenom split pointing wire format', '#endif',
        '_Static_assert(MATRIX_ROWS == 10 && MATRIX_COLS == 8, "Unexpected Phenom matrix");',
    ])


def settings_types():
    pointing = (ERG / "src/eh_pointing.h").read_text()
    rgb = (ERG / "ergohaven_rgb.h").read_text()
    return "\n".join([
        type_definition(pointing, "enum", "orientation_t"),
        type_definition(pointing, "enum", "split_pointing_device_id_t"),
        type_definition(pointing, "enum", "split_pointing_side_t"),
        type_definition(pointing, "struct", "kb_settings_split_pointing_t"),
        type_definition(pointing, "union", "kb_settings_pointing_t"),
        re.search(r"^#define EH_RGB_LAYER_COUNT .+", rgb, re.M).group(),
        type_definition(rgb, "struct", "kb_settings_led_colors_t"),
    ])


PREAMBLE = r'''
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crc.h"
#define dprintf(...) ((void)0)
'''

SHARED_MEMORY = r'''
typedef struct {
    rpc_sync_info_t rpc_info;
    uint8_t rpc_m2s_buffer[RPC_M2S_BUFFER_SIZE];
    uint8_t rpc_s2m_buffer[RPC_S2M_BUFFER_SIZE];
} split_shared_memory_t;
'''

# Only serial I/O is modeled: offsets/lengths and dispatch come from the QMK
# transport and transaction table, including callbacks under the split lock.
WIRE = r'''
static split_shared_memory_t master_memory, peer_memory;
static split_shared_memory_t *split_shmem = &master_memory;
static bool master = true, connected = true, corrupt_info, in_receiver, split_locked;
static int fail_stage = -1, fail_channel = -1, active_channel = -1;
static unsigned attempts[NUM_TOTAL_TRANSACTIONS];
static uint32_t now;
static bool is_keyboard_master(void) { return master; }
static bool is_transport_connected(void) { return connected; }
static uint32_t timer_read32(void) { return now; }
static uint32_t timer_elapsed32(uint32_t previous) { return now - previous; }
static void split_shared_memory_lock(void) { assert(!split_locked); split_locked = true; }
static void split_shared_memory_unlock(void) { assert(split_locked); split_locked = false; }

static bool soft_serial_transaction(int8_t id) {
    split_transaction_desc_t trans = split_transaction_table[id];
    if (id == PUT_RPC_INFO) {
        active_channel = master_memory.rpc_info.payload.transaction_id;
        assert(active_channel > GET_RPC_RESP_DATA && active_channel < NUM_TOTAL_TRANSACTIONS);
        ++attempts[active_channel];
    }
    if (id == fail_stage && (fail_channel == -1 || fail_channel == active_channel)) return false;
    assert(!in_receiver);
    uint8_t *request = split_trans_initiator2target_buffer(&trans);
    uint8_t *response = split_trans_target2initiator_buffer(&trans);
    in_receiver = true;
    split_shmem = &peer_memory;
    split_shared_memory_lock();
    if (trans.initiator2target_buffer_size) {
        memcpy(split_trans_initiator2target_buffer(&trans), request, trans.initiator2target_buffer_size);
    }
    if (id == PUT_RPC_INFO && corrupt_info) peer_memory.rpc_info.checksum ^= 1;
    if (trans.slave_callback) {
        trans.slave_callback(trans.initiator2target_buffer_size, split_trans_initiator2target_buffer(&trans),
                             trans.initiator2target_buffer_size, split_trans_target2initiator_buffer(&trans));
    }
    if (trans.target2initiator_buffer_size) {
        memcpy(response, split_trans_target2initiator_buffer(&trans), trans.target2initiator_buffer_size);
    }
    split_shared_memory_unlock();
    split_shmem = &master_memory;
    in_receiver = false;
    return true;
}
'''


def transport():
    header = (SPLIT / "transactions.h").read_text()
    wire = (SPLIT / "transport.h").read_text()
    rpc = (SPLIT / "transactions.c").read_text()
    serial = (SPLIT / "transport.c").read_text().split("#else // USE_I2C", 1)[1]
    callbacks = ("slave_rpc_info_callback", "slave_rpc_exec_callback")
    return "\n".join([
        f'#include "{SPLIT / "transaction_id_define.h"}"',
        wire[wire.index("#ifndef RPC_M2S_BUFFER_SIZE"):wire.index("\nvoid transport_master_init")],
        type_definition(wire, "struct", "rpc_sync_info_t"),
        re.search(r"^typedef void \(\*slave_callback_t\).*;", header, re.M).group(),
        type_definition(header, "struct", "split_transaction_desc_t"),
        SHARED_MEMORY,
        "\n".join(re.findall(r"^#define split_(?:shmem_offset_ptr|trans_\w+).+", header, re.M)),
        rpc[rpc.index("#define sizeof_member"):rpc.index("#define transport_exec(")],
        *[re.search(r"^void " + name + r"\([^\n]*;", rpc, re.M).group() for name in callbacks],
        "static split_transaction_desc_t split_transaction_table[NUM_TOTAL_TRANSACTIONS] = {",
        *[re.search(r"^\s*\[" + name + r"\][^\n]+", rpc, re.M).group()
          for name in ("PUT_RPC_INFO", "PUT_RPC_REQ_DATA", "EXECUTE_RPC", "GET_RPC_RESP_DATA")],
        "};",
        WIRE,
        function(serial, "transport_execute_transaction"),
        *[function(rpc, name) for name in ("transaction_register_rpc", *callbacks, "transaction_rpc_exec")],
        *[function((ERG / "src/eh_split_sync.h").read_text(), name)
          for name in ("eh_sync_settings", "eh_sync_settings_ack")],
    ])


SETTINGS_STORAGE = r'''
static kb_settings_led_colors_t desired_led, peer_led;
static kb_settings_split_pointing_t desired_devices, peer_devices;
static kb_settings_pointing_t desired_pointing, peer_pointing;
static kb_settings_led_colors_t get_settings_led_colors(void) { return desired_led; }
static kb_settings_split_pointing_t get_split_pointing_settings(void) { return desired_devices; }
static kb_settings_pointing_t get_settings_pointing(void) { return desired_pointing; }
static void check_apply_context(void) {
#ifdef FIXTURE_PHENOM
    assert(!split_locked && in_receiver && !master);
#else
    assert(split_locked && in_receiver);
#endif
}
static void set_settings_led_colors(kb_settings_led_colors_t value) {
    check_apply_context(); peer_led = value;
}
static void set_split_pointing_settings(kb_settings_split_pointing_t value) {
    check_apply_context(); peer_devices = value;
}
static void set_settings_pointing(kb_settings_pointing_t value) {
    check_apply_context(); peer_pointing = value;
}
'''

PHENOM_PERIPHERALS = r'''
static uint32_t peer_raw, local_raw = VIA_EEPROM_LAYOUT_OPTIONS_DEFAULT;
static phenom_via_config_t peer_config;
static bool injection_pending, injected;
void via_set_layout_options_kb(uint32_t value);
uint32_t via_set_layout_options_normalize_kb(uint32_t value);
static uint32_t raw_setting(uint32_t value) {
    return (VIA_EEPROM_LAYOUT_OPTIONS_DEFAULT & ~0x3u) | value;
}
static uint32_t via_get_layout_options(void) {
    assert(!split_locked);
    uint32_t value = in_receiver ? peer_raw : local_raw;
    if (!in_receiver && injection_pending) {
        injection_pending = false;
        if (split_transaction_table[RPC_PHENOM_CONFIG].slave_callback) {
            // Model a transport interrupt during the local EEPROM read.
            uint32_t incoming = raw_setting(2);
            uint8_t ack = 0xff;
            injected = true;
            assert(transaction_rpc_exec(RPC_PHENOM_CONFIG, sizeof(incoming), &incoming, 1, &ack));
        }
    }
    return value;
}
static void via_set_layout_options(uint32_t value) {
    assert(!split_locked);
    value = via_set_layout_options_normalize_kb(value);
    via_set_layout_options_kb(value);
    if (in_receiver) peer_raw = value; else local_raw = value;
}
/* Sensors and the independent LCD scheduler are outside this test seam. */
static void phenom_apply_device_config(void) {}
static void phenom_lcd_runtime_init(void) {}
static void phenom_lcd_runtime_task(void) {}
static bool phenom_update_lcd_owner(void) { return false; }
'''


def phenom_owner():
    pointing = PHENOM.read_text()
    start = pointing.index("/* Legacy split settings mailbox")
    return "\n".join([
        type_definition(pointing, "union", "phenom_via_config_t"),
        declarations(pointing, ("phenom_via_config", "phenom_synced_raw", "phenom_synced_raw_valid",
                                "phenom_synced_devices", "phenom_synced_devices_valid",
                                "phenom_synced_led_colors", "phenom_synced_led_colors_valid",
                                "phenom_applied_raw", "phenom_applied_devices_valid")),
        PHENOM_PERIPHERALS,
        "\n".join(re.findall(r"^#define PHENOM_(?:LAYOUT_SCHEMA|\w+_SHIFT)\w* .+", pointing, re.M)),
        *[function(pointing, name) for name in ("phenom_upgrade_raw", "via_set_layout_options_normalize_kb",
                                               "via_set_layout_options_kb")],
        pointing[start:pointing.index("void keyboard_post_init_user(void)", start)],
        *[function(pointing, name) for name in ("keyboard_post_init_user", "housekeeping_task_user")],
        r'''
_Static_assert(sizeof(kb_settings_split_pointing_t) == 40, "Unexpected Phenom settings layout");
_Static_assert(sizeof(kb_settings_split_pointing_t) <= RPC_M2S_BUFFER_SIZE, "Phenom settings exceed RPC capacity");
static void apply_peer(void) {
    phenom_via_config_t master_config = phenom_via_config;
    phenom_via_config = peer_config;
    master = false;
    in_receiver = true;
    split_shmem = &peer_memory;
    for (unsigned i = 0; i < LEGACY_COUNT; ++i) housekeeping_task_user();
    split_shmem = &master_memory;
    in_receiver = false;
    master = true;
    peer_config = phenom_via_config;
    phenom_via_config = master_config;
}
''',
    ])
