# ChordBoy Firmware for the FM-1

A pocket chord instrument firmware for the M-VAVE FM-1: 27 independent chord memories, eight voicings, arpeggiator, strum and manual strings, ten jazz banks, sixteen user banks, editable patch FX, and 32 user sounds on a 240×240 pixel-art display. Supports USB MIDI out, USB/TRS MIDI in, and USB master audio recording.

Built independently on [Felucca 1.6.1](https://github.com/hugelton/Felucca/tree/a53ecf4) by Leo Kuroshita / Hügelton Instruments, using the [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) MIT submodule (`firmware/engines`).

Start with the [player's manual](docs/MANUAL.md) or the [illustrated guide](docs/guide/index.html) (offline bundle in `docs/guide/dist/chordboy-guide.html`). See the [release record](docs/releases/0.5.md) for package hashes, measured budgets, and checks.

## Submodules

Initialize the `Felucca-Engines` submodule before building or running host tests:

```sh
git submodule update --init
```

## Build

Device compilation requires the Linux x86_64 JieLi `pi32v2` toolchain, the official AC79 SDK inputs, and Docker image `fm1-build` (see [BUILDING.md](BUILDING.md) for prerequisites):

```sh
CHORDBOY_BUILD_HOST=user@build-host ./tools/remote_build.sh
```

`remote_build.sh` copies the repository to an isolated cache on `CHORDBOY_BUILD_HOST`, runs `build.sh` inside the `fm1-build` container, and downloads `build/` (`chordboy.fwsc`, `chordboy.bin`, `chordboy.elf`, `loader/ota.bin`, and `remote-build.log`). Overrides: `CHORDBOY_BUILD_HOST`, `CHORDBOY_BUILD_DIR`, `CHORDBOY_REMOTE_TOOLCHAIN`, `CHORDBOY_REMOTE_SDK`, `CHORDBOY_BUILD_IMAGE`.

## Install

Follow [docs/INSTALL.md](docs/INSTALL.md). After backing up your device and verifying the firmware package:

```sh
python3 tools/fm1_install.py /path/to/chordboy.fwsc
```

## Test and Simulate

```sh
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh
python3 tests/chordboy_release_test.py
sh web/emu/build.sh --app chordboy
node tests/chordboy_emu_test.mjs
./tools/render_chordboy.sh
python3 docs/guide/build.py
python3 -m http.server 8790 --directory build/chordboy-emu
```

Open `http://localhost:8790/` to run the WebAssembly emulator. Emscripten, Node.js, Python Pillow, and fontTools are required for the full capture and guide checks.

## Documentation

[Architecture](docs/ARCHITECTURE.md) · [Controls](docs/CONTROLS.md) · [Banks and note tables](docs/BANKS.md) · [Sound/FX](docs/SOUND.md) · [Provenance](docs/PROVENANCE.md) · [Budgets](docs/BUDGETS.md)

## License & Attribution

GPL-3.0-only as a whole — see [LICENSE](LICENSE), [LICENSING.md](LICENSING.md), [CREDITS.md](CREDITS.md), and [LICENSES/](LICENSES/). Built on [Felucca](https://github.com/hugelton/Felucca) (GPL-3.0) and [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) (MIT). ChordBoy is independent of M-VAVE and Hügelton Instruments.
