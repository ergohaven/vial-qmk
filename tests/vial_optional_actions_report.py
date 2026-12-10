#!/usr/bin/env python3
"""Preprocessor-only contract for the real Vial optional-action producer.

No object, firmware, or test binary is built. Extract the actual count case,
preprocess its feature guards and interpret its constant wire assignments.
"""
import ast
from pathlib import Path
import re
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]


def report(defines=()):
    source = (ROOT / "quantum/vial.c").read_text()
    start = source.index("case dynamic_vial_get_number_of_entries: {")
    end = source.index("\n#ifdef VIAL_TAP_DANCE_ENABLE", start)
    body = source[start:end]
    # Header contains only report constants, not any target dependencies.
    header = ROOT / "quantum/vial_optional_actions.h"
    prefix = header.read_text() if header.exists() else ""
    prefix = prefix.replace("#pragma once", "")
    for name in ("VIAL_TAP_DANCE_ENTRIES", "VIAL_COMBO_ENTRIES",
                 "VIAL_KEY_OVERRIDE_ENTRIES", "VIAL_ALT_REPEAT_KEY_ENTRIES"):
        prefix += f"\n#define {name} 3\n"
    args = ["cpp", "-P", "-x", "c"] + [f"-D{item}" for item in defines] + ["-"]
    result = subprocess.run(args, input=prefix + "\n" + body, text=True,
                            capture_output=True, check=True)
    values = bytearray(32)
    for index, expression in re.findall(r"msg\[([^]]+)\]\s*=\s*([^;]+);", result.stdout):
        expression = re.sub(r"\((?:u?int(?:8|16|32)_t)\)", "", expression)
        expression = expression.replace("\n", " ")
        expression = re.sub(r"\b(0x[0-9a-fA-F]+|[0-9]+)[uUlL]+\b", r"\1", expression)
        parsed = ast.parse(expression.strip(), mode="eval")
        allowed = (ast.Expression, ast.Constant, ast.BinOp, ast.UnaryOp, ast.BitOr,
                   ast.BitAnd, ast.LShift, ast.RShift, ast.Add, ast.Sub, ast.Invert)
        if any(not isinstance(node, allowed) for node in ast.walk(parsed)):
            raise AssertionError(f"nonconstant wire assignment: {expression}")
        value = eval(compile(parsed, "<wire>", "eval"), {"__builtins__": {}}, {})
        if isinstance(value, str):
            value = ord(value)
        offset = 31 if index.strip() == "length - 1" else int(index)
        values[offset] = value & 255
    return values


class OptionalActionReport(unittest.TestCase):
    def test_versioned_report_preserves_counts_and_legacy_features(self):
        data = report(("NO_DEBUG", "CAPS_WORD_ENABLE", "LAYER_LOCK_ENABLE"))
        self.assertEqual(data[:4], bytes([3] * 4))
        self.assertEqual(data[31], 3)
        self.assertEqual(data[4:10], b"QMAF\x01\x04")
        self.assertEqual(data[10:31], bytes(21))

    def test_optional_actions_follow_dispatch_guards(self):
        flags = ("NO_DEBUG", "DYNAMIC_MACRO_ENABLE", "DYNAMIC_MACRO_SIZE=128",
                 "GRAVE_ESC_ENABLE", "SPACE_CADET_ENABLE", "KEY_LOCK_ENABLE",
                 "ENABLE_COMPILE_KEYCODE", "SEND_STRING_ENABLE")
        self.assertEqual(report(flags)[10:12], b"\x2f\x00")
        self.assertEqual(report(flags + ("DYNAMIC_MACRO_USER_CALL",))[10], 0x2e)
        small_buffer = tuple(item for item in flags if not item.startswith("DYNAMIC_MACRO_SIZE="))
        self.assertEqual(report(small_buffer + ("DYNAMIC_MACRO_SIZE=1",))[10], 0x2e)
        for define, bit in (("GRAVE_ESC_ENABLE", 1), ("SPACE_CADET_ENABLE", 2),
                            ("KEY_LOCK_ENABLE", 3), ("ENABLE_COMPILE_KEYCODE", 5)):
            self.assertEqual(report(("NO_DEBUG", "SEND_STRING_ENABLE", define))[10], 1 << bit)
        self.assertEqual(report(("NO_DEBUG", "DYNAMIC_MACRO_ENABLE", "DYNAMIC_MACRO_SIZE=128"))[10], 1)

    def test_debug_requires_executable_dispatch_and_output(self):
        self.assertEqual(report(("CONSOLE_ENABLE",))[10], 0x10)
        self.assertEqual(report(("CONSOLE_ENABLE", "NO_DEBUG"))[10], 0)
        self.assertEqual(report(("CONSOLE_ENABLE", "NO_PRINT"))[10], 0)
        self.assertEqual(report()[10], 0)

    def test_make_requires_its_host_output_path(self):
        self.assertEqual(report(("NO_DEBUG", "ENABLE_COMPILE_KEYCODE"))[10], 0)
        self.assertEqual(report(("NO_DEBUG", "SEND_STRING_ENABLE"))[10], 0)
        self.assertEqual(report(("NO_DEBUG", "ENABLE_COMPILE_KEYCODE", "SEND_STRING_ENABLE"))[10], 0x20)

    def test_rgb_mode_definitions_do_not_prove_preset_keycode_handlers(self):
        defines = ("NO_DEBUG", "RGBLIGHT_ENABLE", "RGB_MATRIX_ENABLE",
                   "RGBLIGHT_EFFECT_BREATHING", "RGBLIGHT_EFFECT_RAINBOW_MOOD",
                   "RGBLIGHT_EFFECT_RAINBOW_SWIRL", "RGBLIGHT_EFFECT_SNAKE",
                   "RGBLIGHT_EFFECT_KNIGHT", "RGBLIGHT_EFFECT_CHRISTMAS",
                   "RGBLIGHT_EFFECT_STATIC_GRADIENT", "RGBLIGHT_EFFECT_RGB_TEST")
        self.assertEqual(report(defines)[12:14], bytes(2))


if __name__ == "__main__":
    unittest.main()
