# Macropad v3 Doom trial build

Only `ergohaven/macropad/rev3:v3` supports this experiment. Without
`EH_DOOM_TRIAL=yes`, the board uses the original linker and UF2 recipe.

Set `EH_DOOM_WAD` to an absolute path (no spaces) to the packed femto-doom
WAD, built for a **120×80 screen and 120×80 view**. Match the final converter's
texture shift with `EH_DOOM_TEXTURE_SHIFT` (default `0`). No WAD is included
in this source tree.

Run from the QMK repository with the project's pinned ARM GCC 15.2.0 on PATH:

```sh
make -j4 ergohaven/macropad/rev3:v3:uf2 \
  BUILD_DIR=/path/to/separate/managed/trial-build \
  QMK_LINK_RESPONSE_FILE=yes SKIP_GIT=yes QMK_USERSPACE=. \
  EH_DOOM_TRIAL=yes EH_DOOM_WAD=/absolute/path/to/packed.wad
```

The `:uf2` target leaves the checked UF2 and its ELF in `BUILD_DIR`; use only
that UF2 for a BOOTSEL trial. Do not convert a flat `.bin` or erase the chip.
The ordinary QMK flash payload ends at or below offset `0xAC000`, preserving
at least 16 KiB before the `0xB0000` settings boundary. The game's read-only
XIP section is at offsets `[0x3BE000, 0x400000)`, after the last background
erase sector. It also contains the trial's read-only Vial definition;
the standard build leaves its definition in the QMK application as before.
`eh_doom_wad_start` and `eh_doom_wad_end` delimit only the original WAD bytes.
Routine writable data uses the original RAM regions.
The packer numbers full 4 KiB sectors in each interval and emits no UF2
blocks for the settings or background sectors between them.
