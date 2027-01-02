#!/bin/bash
# packs the boot menu into ../src/menu.h and the letters (sfonts.py makes them) into ../src/sfont.h
cd "$(dirname "$0")"; python3 pack.py
