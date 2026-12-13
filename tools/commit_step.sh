#!/bin/sh
export PATH=/c/Users/HP/AppData/Local/Temp/kernel-toolchain/bin:/c/Program\ Files/Git/usr/bin:$PATH
export SHELL=/bin/sh
export LIMINE_DIR=/c/Users/HP/AppData/Local/Temp/kernel-toolchain/limine/limine-binary
cd /c/Users/HP/Documents/GitHub/Kernel
mkdir -p /c/tmp/kernel-verify
python3 tools/verify/verify_regression.py
echo verify_status:$?
