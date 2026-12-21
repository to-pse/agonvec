#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."

build() {
    make -s clean
    test ! -e build/host
    test ! -e build/adl
    make -s CONFIG=release all
    make -s CONFIG=development all
    for config in release development; do
        build/host/"$config"/smoke | grep -F " host $config"
        grep -aFq " ADL $config" build/adl/"$config"/smoke.bin
    done
}

build
checksums=$(sha256sum build/host/*/smoke build/adl/*/smoke.bin)
build
printf '%s\n' "$checksums" | sha256sum -c -
