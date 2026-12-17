# Universal Symbols regressions

Python 3 and native GCC suffice; no Git history, sibling checkout, ARM toolchain
or installed Python package is an input. Run from any working directory:

```sh
python3 tests/ergohaven/universal_symbols/check_descriptors.py
RUEN_BUILD_DIR=/absolute/disposable/output python3 tests/ergohaven/universal_symbols/run.py
RUEN_BUILD_DIR=/absolute/disposable/output RUEN_ACCEPTANCE=ruen_storage.c python3 tests/ergohaven/universal_symbols/run.py
RUEN_BUILD_DIR=/absolute/disposable/output RUEN_ACCEPTANCE=windows_sync_regression.c python3 tests/ergohaven/universal_symbols/run.py stale
```

Locally admit output through the owner's managed-storage wrapper first. The runner
reuses `current.c` and `current` in `RUEN_BUILD_DIR`; do not select a source or
accepted-artifact directory. It does not create an output directory implicitly
under this repository.

Default board is `KEYBOARD_ergohaven_phenom_rev1`. Set `RUEN_BOARD` to
`KEYBOARD_ergohaven_phenom_mini_rev1`, `KEYBOARD_ergohaven_phenom_micro_rev1`,
`KEYBOARD_ergohaven_sm62`, `KEYBOARD_ergohaven_macropad_rev2` or
`KEYBOARD_ergohaven_macropad_rev3` for the other shipping configurations.
The Windows fixture accepts `stale`, `controls`, `sequence`, and `macro-phase`;
an unknown case fails. For the exclusion control use
`RUEN_ACCEPTANCE=ruen_legacy_control.c` with `RUEN_BOARD=KEYBOARD_ergohaven_hpd_rev3`.

The runner compiles the complete production RuEn header/owner (only includes are
removed), the RuEn display cases and QSID handlers and registration entries.
Split runs include the board config and QMK transaction ID definitions. It
simulates HID, clock, EEPROM and split I/O, not physical OS timing or character
output. The acceptance fixture covers the nine appended actions, modifier/chord
independence, display legends, macOS geometry and split reconnect/retry/role
changes. The storage fixture checks legacy flags, QSID validation, reboot and
reset, the untouched core user word and one-time Phenom trial migration.
Queued stale feedback is tested; legacy feedback has no generation/timestamp,
so stale reports first arriving after a newer request remain a known limitation.

`legacy_descriptors.json` freezes only custom keycodes, layouts and settings from
upstream `8023febafbae2e1c965baf14b8e10d246c25b0fa` for Phenom/Mini/Micro v1.
The descriptor regression uses the firmware's `cpp -I. -P` step and checks
76 prior slots on each Phenom (honoring Main's Swap Host assignment on Full and
Mini) and 67 on SM62, Macropad rev2/rev3 and rev2 CCW. All seven definitions must
append the same nine symbols, expose one shared QSID 103 menu and retain the other
descriptor contracts. The regression never needs the historical Git objects.
