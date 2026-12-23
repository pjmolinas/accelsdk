#!/bin/sh
# Reassembles the Atari BIOS. Only needed after editing core/bios.s. Requires cc65.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
ca65 core/bios.s -o build/bios.o
ld65 -C core/bios.cfg -o build/bios.bin build/bios.o
python3 tools/bin2h.py build/bios.bin core/bios_rom.h
