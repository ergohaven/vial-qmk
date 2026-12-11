# Phenom Universal Symbols regressions

Python 3 and native GCC suffice; no Git history, sibling checkout, ARM toolchain
or installed Python package is an input. Run from any working directory:

```sh
python3 tests/ergohaven/universal_symbols/check_descriptors.py
RUEN_BUILD_DIR=/absolute/disposable/output python3 tests/ergohaven/universal_symbols/run.py
RUEN_BUILD_DIR=/absolute/disposable/output RUEN_ACCEPTANCE=windows_sync_regression.c python3 tests/ergohaven/universal_symbols/run.py stale
```

Locally admit output through the owner's managed-storage wrapper first. The runner
reuses `current.c` and `current` in `RUEN_BUILD_DIR`; do not select a source or
accepted-artifact directory. It does not create an output directory implicitly
under this repository.

Default board is `KEYBOARD_ergohaven_phenom_rev1`. Set `RUEN_BOARD` to
`KEYBOARD_ergohaven_phenom_mini_rev1` or `KEYBOARD_ergohaven_phenom_micro_rev1`
for family controls. The Windows fixture accepts `stale`, `controls`, `sequence`,
and `macro-phase`; an unknown case fails. For exclusion controls use
`RUEN_ACCEPTANCE=ruen_legacy_control.c` with `RUEN_BOARD` set to
`KEYBOARD_ergohaven_sm62`, `KEYBOARD_ergohaven_macropad`, or
`KEYBOARD_ergohaven_hpd_rev3`.

The runner compiles the complete production RuEn header/owner (only includes are
removed) and extracts actual QSID getter/setter bodies and registration entries.
It simulates QMK HID, clock, EEPROM and split transport boundaries, not physical
OS timing or character output. The acceptance fixture checks appended actions,
modifier/chord independence, geometry storage/readback and split RPC controls.
Queued stale feedback is tested; legacy feedback has no generation/timestamp,
so stale reports first arriving after a newer request remain a known limitation.

`legacy_descriptors.json` freezes only custom keycodes, layouts and settings from
upstream `8023febafbae2e1c965baf14b8e10d246c25b0fa` for Phenom/Mini/Micro v1.
The descriptor regression expands current repository-relative JSON includes and
checks all 76 old slots, the nine appended slots, geometry QSID103, unchanged
layout/module packing and legacy setting variants. Its execution never needs the
historical Git object.
