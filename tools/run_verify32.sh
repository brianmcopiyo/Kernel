#!/bin/bash
set -euo pipefail
export PATH=/c/Users/HP/AppData/Local/Temp/kernel-toolchain/bin:/c/Users/HP/AppData/Local/Temp/kernel-toolchain/python:/c/Users/HP/AppData/Local/Temp/kernel-toolchain/qemu:/c/Program\ Files/Git/usr/bin:$PATH
export LIMINE_DIR=/c/Users/HP/AppData/Local/Temp/kernel-toolchain/limine/limine-binary
export SHELL=/bin/sh
cd /c/Users/HP/Documents/GitHub/Kernel
make clean
make
make CC=gcc LD=ld clean all
make 8bit 16bit 32bit 64bit
make iso
make smoke
python3 tools/verify/verify_regression.py
echo ALL_VERIFY_OK
