#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
python3 tools/gen_factory_banks.py --check
python3 tools/check_factory_banks.py --check
for name in input output performance motion seq seq_app route_app persistence banks bank_storage backup_protocol; do
    /usr/bin/cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined \
        "tests/chordboy_${name}_test.c" -o "build/chordboy-${name}-test"
    UBSAN_OPTIONS=halt_on_error=1 "build/chordboy-${name}-test"
done
# Felucca fixed-point DSP intentionally uses signed shifts/wrapping, as in its host runner.
/usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu99 -fsanitize=undefined -fno-sanitize=shift \
    -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/chordboy_shell_test.c -lm -o build/chordboy-shell-test
UBSAN_OPTIONS=halt_on_error=1 build/chordboy-shell-test
/usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu11 -fsanitize=undefined -fno-sanitize=shift \
    -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/chordboy_fx_test.c -lm -o build/chordboy-fx-test
UBSAN_OPTIONS=halt_on_error=1 build/chordboy-fx-test
./tools/render_chordboy.sh
python3 tests/chordboy_identity_test.py
python3 tests/chordboy_backup_test.py

if command -v emcc >/dev/null 2>&1; then
    sh web/emu/build.sh --app chordboy
    node tests/chordboy_emu_test.mjs
fi
