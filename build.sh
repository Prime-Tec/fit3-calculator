#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Builds advanced-calculator.f3x. Needs arm-none-eabi-gcc, Python 3 with numpy and Pillow, and a copy of yksen/fit3-toolkit (FIT3_TOOLKIT, or next to this folder).
set -e
cd "$(dirname "$0")"
TK="${FIT3_TOOLKIT:-../fit3-toolkit}"
[ -d "$TK/src/f3x" ] || { echo "Set FIT3_TOOLKIT=/path/to/fit3-toolkit"; exit 1; }
python3 -I "$TK/src/f3x/build_f3x.py" calc.c advanced-calculator.f3x --name "Advanced Calculator" --icon calc_icon.png
