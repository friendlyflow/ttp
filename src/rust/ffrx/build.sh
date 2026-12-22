#!/bin/sh
# Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
# software under the GNU General Public License, version 3; no warranty.
#
# builds ffrx against the flake's pinned rustc (RUST_FFRX, rustc-dev in it):
#   sh build.sh OUT
# run in nix develop, in a slot (gen/slot.sh -v 6000000): rustc_private links
# rustc_driver and LLVM.
set -e
out=${1:?usage: build.sh OUT}
: "${RUST_FFRX:?run it in nix develop}"
SYS=$("$RUST_FFRX/bin/rustc" --print sysroot)
# libLLVM, which librustc_driver links (the rustc derivation's own llvm)
L=$(nix-store -q --references "$RUST_FFRX" | grep -- '-llvm-.*-lib$' | head -1)/lib
cd "$(dirname "$0")"
RUSTC_BOOTSTRAP=1 "$RUST_FFRX/bin/rustc" --edition 2024 -O main.rs -o "$out" -L "$L" \
    -C link-arg=-Wl,-rpath,"$SYS/lib:$L"
