# Ergohaven / Vial native regressions

From the repository root, with Python 3 and native GCC (no Python packages,
ARM toolchain, hardware or submodules required):

```sh
python3 tests/ergohaven/run_native.py /absolute/path/to/scratch-output
python3 util/ci_vial_verify_uid.py
# Only the secure/insecure sampler and shared flag/reset regression:
python3 tests/ergohaven/run_native.py /absolute/path/to/scratch-output --only-unlock
```

All generated C, mock headers, executables and `results.txt` go to the explicit
scratch directory. The runner uses `-std=c11 -Wall -Wextra -Werror` and UBSan,
without warning exemptions. These are standalone native hardware-mock tests,
not QMK's GoogleTest firmware-target runner (`test.mk` is intentionally absent).

The runner includes the actual flash translation units. For Vial command/task,
LCD/reset and home-indicator paths, it extracts complete current function bodies
and supplies only peripheral/dependency mocks. Static assertions check that the
matrix/reset/shared-consumer hooks still invoke those owners. Assertions describe
the expected behavior.

Coverage:

- Exact 3000ms continuous physical unlock hold, delayed first poll, release and
  restart, timer wrap, host cadences from every millisecond to no polling;
  insecure build remains insecure by explicit configuration only. Native unlock
  tests extract the production state declarations as well as the complete task
  and command bodies. They also compare 20000 irregular physical samples against
  the original absolute-hold formula and cover 39 cadence/wrap/long-gap sequences,
  including delays exceeding 16-bit range and a 32-bit half-range gap. Public
  boolean flag declarations are compiled with the production definitions; the
  real dynamic-keymap reset body is tested for temporary unlock and restoration
- All seven shared-home indicators, oneshot mods, caps-word, Mac label selection,
  media/activity visibility at the actual 10000ms production timeout (included
  from `eh_display.h`) and no redundant unchanged-state redraws; macropad
  rev2/rev3 explicitly omit these widgets
- Active-screen brightness after volume load, including zero standby/main
  brightness and zero authoritative volume; inactive-volume guard
- Journal validation/debounce/reboot/rollover, legacy erased-field defaults,
  interrupted saves; reset immediately persists all date/standby defaults and
  preserves every byte outside the journal (including uploaded assets and EEPROM)
- Both 2MiB/20-frame and 4MiB/56-frame background mappings, all supported frame
  counts, seven complete CRC uploads, 32/64-byte reports, 16-bit sequence wrap,
  and speed/EEPROM sentinels
- Pictogram single-slot edits/deletion, first/header sector, straddling record,
  distant slot and final slot; slot50 edit/delete exercises all three backup
  sectors. Power fails before, halfway through and after
  every erase/program operation; failures also interrupt rollback and reboot
  again. Every unrelated slot and every byte outside the pictogram reservation
  must survive. Full collection upload/CRC rejection, CLEAR cancellation, fresh
  slot initialization and v3 legacy read/reboot without destructive migration
- Q1, both chip sizes: silently drop every live page program of slot24/slot50,
  including the final header rewrite. All 96 one-shot failures per chip must
  return FLASH_ERROR and restore the exact old package. Two persistent failures
  per chip must retain armed undo through a failed reboot recovery, then restore
  after the injected fault clears
- Q2, both chip sizes: corrupt checksum, magic, count, offsets or part of a pending
  descriptor after a real torn live erase. With an invalid live collection, each
  subsequent slot save must fail with zero flash writes and leave live/backup
  bytes untouched. Explicit bulk replacement/CLEAR still work; a valid live
  package with an incomplete descriptor is not destructively reinitialized

The flash mock enforces erase/page alignment, chip bounds and NOR 1-to-0 writes.
Torn writes model a half-completed operation, not all possible analog failure
patterns. Silent no-op programming and separate descriptor corruption are
additional fault models, not equivalent to ordinary interrupted power. No test
claims ARM linking/size, USB driver integration, real LVGL
rendering, physical scan/encoder cadence, watchdog timing or flash endurance.

## Complete CI wave

`build-ergohaven.yml` is the ordinary manual firmware build. It compiles the
official targets natively on Ubuntu, uploads UF2 files and merges successful
output into `ergohaven_fw`. It does not run Docker, the native regression wave
or policy/proof reuse. The matrix comes from
`util/ci_ergohaven_release_scope.py --matrix`; do not maintain a second target list.
Use the checksummed ARM toolchain pinned by that workflow. Keep its release URL,
SHA-256 and compiler-version check aligned when updating it; do not change
firmware features or flash/storage reservations to accommodate a compiler change.

Pull requests and pushes to `main` or `ci/source-check` retain the lightweight
UID and workflow contracts in `ci.yml` when GitHub Actions is available. These
remote checks are not a source-publication dependency. From a clean, committed
canonical `main`, run:

```sh
python3 -B util/publish_ergohaven.py
```

The publisher runs the same UID and workflow/policy checks locally against the
exact commit, then performs one normal fast-forward push to `main`. Any failed
or timed-out check, source change, destination advance, unexpected identity or
protection change stops publication. Logs and source-bound receipts are retained
under `.git/ergohaven-publish/`. This route neither writes hosted check statuses
nor stages or deletes the historical `ci/source-check` ref. Required remote
status checks must be absent under the maintainer-approved local-check policy;
branch protection and the force-push/deletion prohibitions remain enabled. The
publisher never changes repository protection itself. Local checks do not impose
a server-side check requirement on other contributors; use this publisher for
maintained source updates. This path does not dispatch a firmware or native build.

Tagged releases and manually requested pre-releases use `release-validation.yml`.
It requires the complete official container firmware matrix, pinned-LVGL native
wave, required-result gate and source-bound proof uploads. Both release profiles
are unconditional; caller events and previous PR proofs cannot turn a release
into partial qualification. `product-scope.yml` verifies the Ergohaven-only
namespace, frozen archive, release inventory and active Vial UIDs. The final
release gate requires both complete product qualification and product-scope
success. Foreign-keyboard mass compilation is not part of this product-only fork.

To run the same serial native wave locally, read
[the focused Macropad CLI contract](README.macropad.md), then use external output
and the exact pinned LVGL checkout:

```sh
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s tests/ergohaven -p test_run_ci.py -v
PYTHONDONTWRITEBYTECODE=1 python3 tests/ergohaven/run_ci.py /absolute/scratch/ci-native --lvgl /path/to/pinned/lvgl
```

The wave runs serially, including shared and split RGB-layer regressions. SM62
production qualification uses the same runner, not a second CI job or parallel
runner. It covers
application-layout/legacy/cached/delta/RLE split, defaults, flash reservation and
backend guards, peer backlight/power/rejoin/RPC, startup/FIFO/Default storage,
post-init preservation, real base-LVGL keymap/player, resident100, compact USB,
100-profile fresh-process restart and byte-exact readback, complete macro fault
campaigns, locked boot and optional-Vial ingress, settings deadlines, production-C
interop and path/optimization guards, GPIO/geometry and LVGL profile contracts,
and source-extracted processing/display/debounce/peer-capture controls.

`sm62_interop/fixtures.py` generates deterministic FULL4560 **test inputs** from
its independent interop producer; frozen original digests remain tested. Those
inputs still feed compact-USB compatibility. Restart instead consumes the actual
`resident100_native.c` producer: `run_resident100.py` creates `resident100/fixtures`
and the wave explicitly sets `SM62_FIXTURE_DIR` to that directory. Its 100 distinct
maximum records retain keycode9 at logical control0 / physical matrix[0][5], zero
active encoder stacks, and a 22-byte `A` layer0 name. The restart oracle checks
those exact values, not `BEGIN.name`: public display names prefer the selected
encoder-stack name or the layer name before falling back to the application name.
Both producers and all byte-exact restart/READ/delete/no-wear assertions remain.
`run_sm62_layout_reserve.py` already invokes the real flash-backend probe; the
compatibility alias `run_resident_three.py` is not run twice.

`test_native_fixture_boundaries.py`, included by `test_run_ci.py`, audits the
complete generated C at the compiler boundary without invoking GCC. It checks
unchanged production HID/processor bodies, the real shared Vial firewall, NOR
linkage, normal TD-disabled preservation geometry, actual C producer wiring,
trace-header inclusion and pinned self-contained peer controls. Construction
checks mock LVGL admission only to reach generation; the normal native runners
still validate all 606 base blobs before compilation. Optional
`NATIVE_FIXTURE_EVIDENCE=/absolute/path` retains generated C and input hashes.
These Python contracts and their corruption/permissive-firewall mutation controls
are **not native behavior passes** and never replace the complete wave.

Rendering/processor fixtures share `native_resident_boundary.py`: erased NOR reads,
actual geometry/declarations, and assertion-failing writes (not fake successful
storage). Persistent suites retain their writable NOR model. Post-init uses the
shipping 40 reserved TD bytes with TD disabled, Combo32 and KO32; repeat/scan
remain explicitly TD-enabled engine/synthetic-cost controls, not normal TD or
physical scan-time certification. Scan uses the production no-op trace header.

`run_peer_capture.py` keeps all role/side, release, callback and transport checks.
Its historical missing-hook control is frozen from source revision
`05ec665ecf879b3eee4362d966980365bbd34663`; the unreachable-observer control is
an explicitly labeled wrong-dispatch mutation of pinned
`d5bc1f85726bf282fba6951c5568c2acc9e0c77b` source, not a claimed reconstruction of
an unavailable private checkout. `peer_capture_controls.json` records provenance
and SHA256 pins; neither Git history nor sibling checkouts are execution inputs.

The wave continues after a failed command and returns nonzero if any command
fails. Command count is not a test/assertion count. CLI output must be fresh,
absolute after resolution, and outside the source checkout and its ancestors.
The runner scopes child `TMPDIR` and `AGENT_BUILD_CACHE` to its external wave
output so the strict source-backed interop/deadline consumers also work on hosted
CI. Locally, admit the wave through the owner's managed-storage wrapper first;
this environment variable does not authorize bypassing its budget gate.

CI initializes **only** `lib/lvgl`, verifies HEAD equals
`e19410f8f8a256609da72cff549598e0df6fa4cf`, and uses system GCC/Python, make and
GNU binutils. Supply that same initialized `lib/lvgl` to `--lvgl`: several original
SM62 generators intentionally resolve the repository dependency directly. All
production SINGLE LVGL probes validate the complete pinned base; no cooperative
patches are applied. No full MCU dependency initialization or companion-app
checkout is needed for this wave. Full firmware builds remain in the official
matrix. Native success does not certify ARM linking, size or physical behavior.

Historical/prototype-only runners are deliberately not promoted to SINGLE CI:
`run_sm62_display.py` (partial-frame cooperative cases), `run_sm62_timer_ownership.py`,
`run_sm62_orbit_idle.py`, `sm62_test19/run_rows28.py`, and board-local
`run_cooperative_spike.py`, `run_display_candidate.py`, `run_display_guards.py`
require the absent experimental five-file LVGL overlay, its approved timer,
cooperative slicing, or old private absolute inputs. Shipping SINGLE has
`SM62_OLD_RENDERER`, base LVGL and no slice-ms define; changing runtime or supplying
that overlay just to pass historical tests would qualify a different product.
`sm62_usb_identity/run.py --firmware-only --phase ci` executes the existing real
serial-formatter and hardware-ID-provider cases using shipping config macros,
including its `#undef SERIAL_NUMBER` against a command-line model serial. This
portable mode needs only the native compiler; it does not claim normal generated
ARM-build flag resolution or companion Rust key routing. The original full mode
still requires saved ARM flags and the companion host source; that cross-project
boundary remains separate final qualification. The old
`tests/sm62_matrix_port.py` is an archival QMK-CLI header-generation
probe; current production GPIO/all-62-layout identity is guarded by
`test_sm62_production_board.py`, alongside the official SM62 firmware build.

## Focused Macropad БАГ-002 / БАГ-004 regressions

```sh
python3 tests/ergohaven/run_macropad_bugs.py /absolute/scratch/encoder --only 002
python3 tests/ergohaven/run_macropad_bugs.py /absolute/scratch/labels --only 004 --lvgl /path/to/initialized/lib/lvgl
```

Add `--ref d531ecf18f4226ab6de04b3b2784500f1979b67f` to compile the same
assertions against the original production source (both must fail behaviorally).
Only test fixtures remain current with `--ref`; production bodies/declarations
and fonts are read with `git show`. No source checkout is modified by the runner.
All generated code, executables and assertion output (`results.txt`) stay in
the explicit output directory. GCC and Python stdlib suffice.

002 compiles the actual pre-process hook, QMK event types/predicates, Macropad
screen transition/encoder functions and complete HID application-layout section.
Only timers, layer-state primitives, screen load/power/animation sinks, downstream
Vial dispatch and unrelated user/RuEn hooks are substituted. It covers native
event queue identity, QMK fallback, modifier-wrapped volume, layer transparency,
selected stacks, press/release, timeout and unavailable host volume. Runtime
profiles are synthetic in-memory fixtures, not a live companion session.

004 compiles the production keycode formatting functions, builtin-icon selector,
key-content renderer, label buffers and unmodified 20/28px fonts with real LVGL
software layout/rasterization. It checks a 74x43 tile, short and long combinations,
scroll frames, nonempty text pixels confined to the tile, left/right and Mac/Linux
labels, adjacent-buffer sentinels and basic/modtap/OSM/icon controls. The initialized
LVGL source must contain commit `e19410f8f8a256609da72cff549598e0df6fa4cf`;
every tracked C/header blob is checked against it before compilation. A read-only
copy of an existing initialized submodule also works. Hardware and OS detection
are synthetic; the surrounding screen/style tree is a minimal fixture, not the
full device initialization or the user's private layout. No ARM link, physical
display/USB or companion-native OS-action execution is certified.

Both probes use `-Wall -Wextra -Werror` and UBSan. Only the LVGL probe disables
GCC's `type-limits` warning for QMK's existing unsigned `IS_QK_BASIC` range macro;
it keeps all other warnings fatal. These commands do not run the broader suite.

## Split settings reconciliation

```sh
python3 tests/ergohaven/test_split_state_sync.py
```

Compiles the production initialization, setters, receivers, cache declarations and
housekeeping for Phenom/Mini/Micro and the shared LED-only and LED/pointing paths.
The 120 scenarios cover initial reconciliation, local edits, failures before and
after peer application (including reverting the desired value), observed split
disconnect/reconnect, a booting peer without registered receivers, peripheral send
suppression, the 100ms throttle and unchanged state suppression. Master and peer
layout-option RAM are separate. An injected receive during local EEPROM loading
checks that initialization cannot overwrite an accepted setting. RPC, clock and settings storage are simulated; this does not
verify physical serial timing, EEPROM persistence or whole-keymap equality. The
existing Phenom probe separately executes the real QMK RPC protocol with failures
at all four transaction stages, missing callbacks, corrupt metadata and stale responses (36 cases).
Both halves must run matching firmware; older peers cannot provide the applied
acknowledgement. Silent resets without an observed disconnect are not detected.
