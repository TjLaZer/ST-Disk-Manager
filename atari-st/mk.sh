#!/bin/bash
# builds ST Disk Manager: mk.sh [-DTEST] -> STDISKM.PRG
cd "$(dirname "$0")"; mkdir -p o; CC=${CC:-m68k-elf-gcc}; n=${2:-STDISKM}
m68k-elf-as -m68000 --register-prefix-optional rt/start.s -o o/start.o || exit 1; m68k-elf-as -m68000 --register-prefix-optional rt/px.s -o o/px.o || exit 1; m68k-elf-as -m68000 --register-prefix-optional rt/lb.s -o o/lb.o || exit 1
for f in util sys disk pk pic dis fd view te zip virus gui; do O=-Os; case $f in pic|view|pk|disk|zip) O=-O2;; esac; $CC -m68000 $O -std=gnu99 -fomit-frame-pointer -fno-builtin -ffunction-sections -fno-tree-loop-distribute-patterns -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-array-bounds -Wno-unused $1 -c src/$f.c -o o/$f.o || touch o/fail & done; wait; [ -f o/fail ] && { rm o/fail; exit 1; }
m68k-elf-ld -T rt/link.ld --emit-relocs --gc-sections -o o/p.elf o/start.o o/px.o o/{util,sys,disk,pk,pic,dis,fd,view,te,zip,virus,gui,lb}.o && python3 rt/mkprg.py o/p.elf $n.PRG
