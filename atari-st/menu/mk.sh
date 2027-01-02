#!/bin/bash
cd "$(dirname "$0")"; CC=${CC:-m68k-elf-gcc}; mkdir -p ../o
m68k-elf-as -m68000 --register-prefix-optional mstart.s -o ../o/mstart.o && $CC -m68000 -O2 -std=gnu99 -fomit-frame-pointer -fno-builtin -fno-tree-loop-distribute-patterns -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-unused -c menu.c -o ../o/menu.o && m68k-elf-as -m68000 --register-prefix-optional ../rt/lb.s -o ../o/lb.o && m68k-elf-ld -T ../rt/link.ld --emit-relocs --gc-sections -o ../o/m.elf ../o/mstart.o ../o/menu.o ../o/lb.o && python3 ../rt/mkprg.py ../o/m.elf ../o/MENU.PRG
