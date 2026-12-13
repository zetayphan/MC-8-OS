#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
gcc -m32 -ffreestanding -fno-pie -fno-stack-protector -fno-builtin -Os -c kernel.c -o build/kernel.o
as --32 entry.S -o build/entry.o
ld -m elf_i386 -T linker.ld build/entry.o build/kernel.o -o build/kernel.elf
objcopy -O binary build/kernel.elf build/offline.bin
test "$(wc -c < build/offline.bin)" -le 65536 || { echo "Kernel exceeds BIOS 64 KiB payload" >&2; exit 1; }
as --32 boot.S -o build/boot.o
ld -m elf_i386 -Ttext 0x10000 --oformat binary build/boot.o -o build/boot.bin
python3 iso.py
