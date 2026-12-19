# Ergohaven QMK firmware

Firmware maintained by [Ergohaven](https://eh.works) for our keyboards, macropads and pointing devices. This fork is based on QMK and Vial, with support for configuration through Entropy.

## Firmware and configuration

Download published firmware from [Releases](https://github.com/ergohaven/vial-qmk/releases). Choose the file for your exact model and hardware revision.

Use [Entropy](https://github.com/ergohaven/entropy) to edit your layout, encoder assignments and supported device settings. Vial clients are also supported. Available settings depend on the device and firmware version.

Before updating firmware, export your current layout to a file in Entropy so you can restore it if needed.

For split keyboards, update both halves with matching firmware. Macropad is a standalone device.

## QMK 1.0

Starting with **1.0**, we are restarting QMK release numbering as we bring our QMK and RMK firmware toward feature parity. This is a new numbering series, not a rollback to older firmware. The two implementations retain their own device-specific features and update schedules.

This release adds Entropy-managed application layouts across the Phenom family, Macropad and SM62, refines the SM62 keymap display, and improves pointing-mode controls and encoder behavior. See the [release notes](keyboards/ergohaven/changelog_ru.md#10) for details.

Application layouts require Entropy running on the connected computer. Factory-layout and default-setting changes do not overwrite your saved configuration.

## Release downloads

The official release includes six model-specific UF2 files:

- Phenom rev1 — `1.0_phenom_v1.uf2`
- Phenom Mini rev1 — `1.0_phenom_mini_v1.uf2`
- Phenom Micro rev1 — `1.0_phenom_micro_v1.uf2`
- Macropad v2 — `1.0_macropad_v2.uf2`
- Macropad v3 — `1.0_macropad_v3.uf2`
- SM62 — `1.0_sm62_v1.uf2`

Choose the file matching your model and hardware revision; the files are not interchangeable. Each split model uses the same image for its two halves. Use `SHA256SUMS.txt` from the release to verify your download.

Device sources are in [keyboards/ergohaven](keyboards/ergohaven/). The [release-scope validator](util/ci_ergohaven_release_scope.py) defines the official build inventory.

## Building firmware

Use the QMK CLI, GNU Make 4 or newer, and the [pinned ARM toolchain](#arm-toolchain). Install `qmk` and `requirements.txt` in a Python environment outside the checkout. From the repository root, initialize the pinned submodules and compile the target you want to test. For example, to build Phenom:

```sh
git submodule update --init --recursive
qmk compile -kb ergohaven/phenom/rev1 -km v1
```

List the official keyboard and keymap combinations with:

```sh
python3 util/ci_ergohaven_release_scope.py --matrix
```

### ARM toolchain

Use QMK ARM GCC **15.2.0** from the `qmk/qmk_toolchains` release `v15.2.0-1`. On Linux x86-64, verify the archive before extracting it into a new directory:

```sh
archive=qmk_toolchains-gcc15.2.0-host_linuxX64.tar.zst
curl -fLO "https://github.com/qmk/qmk_toolchains/releases/download/v15.2.0-1/$archive"
printf '%s  %s\n' 6b136919e3526f3f373e91f7d011a006e968a3169262d33cf6efa3e6c605c3ca "$archive" | sha256sum --check --strict
```

After the checksum passes, extract the archive with `tar --zstd`, put the extracted `bin` directory first on `PATH`, and verify `arm-none-eabi-gcc -dumpfullversion` prints `15.2.0`.

### Preparing a release

1. Use a clean checkout of the exact release commit, with all submodules at their pinned commits. Confirm the firmware version and changelog match the intended release. Run the [local release qualification checks](tests/ergohaven/README.md#local-release-qualification) on that commit.
2. Build and stage the six official targets in a new directory outside the checkout (use the actual version in place of `1.0`):

   ```sh
   python3 -B util/build_ergohaven_release.py --version 1.0 --output /absolute/path/to/qmk-1.0 --jobs 4
   (cd /absolute/path/to/qmk-1.0/assets && sha256sum --check SHA256SUMS.txt)
   ```

   To keep verified UF2s between runs, add `--checkpoint-dir /absolute/path/to/qmk-checkpoints` outside the checkout and the release output. After a build or packaging failure, rerun with the same arguments: only missing or damaged targets are built. For a second package from the same commit and toolchain, choose a new `--output` and keep the same checkpoint directory. The scope, UID and package checks still run. Use a fresh checkpoint directory after changing external toolchain components in place (for example, Python packages or GCC sysroot headers).

3. Keep `manifest.json` as a local record of the source commit, compiler and asset hashes. Review `release-notes.md`. When publishing is authorized, create a draft GitHub release for the manifest's exact source commit and attach only the seven files in `assets/`: six UF2s and `SHA256SUMS.txt`. Verify the draft before publishing. The script does not create tags, contact GitHub or upload files.

Run all checks and builds locally. The remaining check workflows are disabled on GitHub; no push, tag or pull request starts a build.

## Upstream and license

This project builds on [QMK](https://github.com/qmk/qmk_firmware) and [Vial](https://github.com/vial-kb/vial-qmk). General firmware development documentation is available at [docs.qmk.fm](https://docs.qmk.fm).

See [LICENSE](LICENSE) for the repository license. Individual files and bundled libraries may carry their own notices.
