# femto-doom engine sources

This directory contains C sources and headers from `src/` and `LICENSE`
from `embedded-doom/femto-doom` revision
`08fb7e7564a551e4c2d3914f7db28a336c94c848`.
The engine source is GPL-2.0-or-later; individual files retain their notices.
Local changes: zero status-bar height when it is disabled (`options.h`),
respect ChibiOS's existing `NOINLINE` (`doomtype.h`), and make two legacy
function declarations prototypes (`g_game.h`).
No WAD, music, levels, or other game assets are vendored here.
