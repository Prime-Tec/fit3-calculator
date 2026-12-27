# Advanced Calculator for the Galaxy Fit3

It works like Google's calculator on your phone. The stock calculator of the Samsung Galaxy Fit3 clears the line at every sign; here the whole sum stays in one line, the answer shows up as you type, and you can go back and fix a typo.

<p align="center"><img src="docs/images/preview.png" alt="Four screens: a sum with a live answer, the functions page, a long line with the cursor in it, the history" width="760"></p>

- **Signs go anywhere:** `−7×−3+√16` works as written.
- **The answer is there before you press `=`.** After `=` it moves into the line, and the next sign goes on from it.
- **Long sums** get smaller letters, then the line scrolls under your finger. Tap it to put the cursor there, hold and slide to move the cursor.
- **`fx`** opens sin, cos, tan, ln, lg, powers, roots, factorials, π, e, Ans and ×10ˣ. `INV` turns them into their inverses, `DEG` switches to radians.
- **History:** pull down from the answer.
- **Exact where it matters:** about 31 digits inside, so `0.1+0.2−0.3` is 0 and `1÷3×3` is 1.
- **Quiet:** no buzz on key presses. The screen stays on while you count and goes dark as usual after ten minutes without a touch.

English and Russian, decimal point or comma by the language of the band.

## Install

You need a band with the [fit3-toolkit](https://github.com/yksen/fit3-toolkit) Application Hub, firmware `R390XXU0AZA3`. Take `advanced-calculator.f3x` from [Releases](../../releases) and add it in the **Apps** tab of the Android app, or from a PC:

```sh
python3 -I fit3-toolkit/src/device/f3x_install.py --addr <band address> install advanced-calculator.f3x
```

On the band it is listed as Calculator.

## Build

```sh
FIT3_TOOLKIT=/path/to/fit3-toolkit ./build.sh
```

`calc.c` is the page and the rules of typing, `calc_math.h` the arithmetic, `calc_font.h` unpacks the glyphs of `calc_fonts.h` (made by `gen_font.py`).

It saves one file, `/user/calc.sav`, 464 bytes, when you close it and only if something changed.

## Licence

[Apache 2.0](LICENSE). The glyphs come from Google Sans and Linux Libertine, both under the SIL Open Font License 1.1. Not affiliated with Google or Samsung.
