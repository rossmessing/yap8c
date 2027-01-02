# yap8c

Yet Another PICO-8 Core: an open reimplementation of the PICO-8 runtime as a RetroArch
(libretro) core. It aims to behave exactly like PICO-8, including where games slow down.
Not affiliated with or endorsed by Lexaloffle.

To make your own games, or to browse and play carts with Splore, buy
[PICO-8](https://www.lexaloffle.com/pico-8.php) from Lexaloffle.

Written with Claude, an AI assistant. Directed and play-tested by Ross Messing, and checked against PICO-8 0.2.7.

**Status: playable, with sound.** Cartridges (`.p8`, `.p8.png`), graphics, sound, music,
controls, mouse, saves, multi-cart games, save states and rewind work.

**Download:** the [releases](https://github.com/rossmessing/yap8c/releases) have it for Windows, Mac, Linux, Android and muOS handhelds.
Unpack the one for your device and follow the `README.txt` inside.

Two ideas set it apart:

1. **One-block machines.** The Lua heap, PICO-8 RAM and counters live in one aligned
   block. A save state is a copy of it. The block sits in a box where every address is the
   same on every device, so states also load elsewhere.
2. **A virtual CPU.** Lua instructions are charged cycles, and a cart that exceeds its
   budget is paused and resumed, so timing doesn't depend on the device.

CPU costs were measured on PICO-8 0.2.7 by timing small carts with `stat(1)`: per
instruction in `third_party/z8lua/yap8c_cost.h`, per function in `src/api.cpp` and
`tools/patch_z8lua.py`, per drawing function in `src/draw.cpp` and `src/text.cpp`.

Sound (`src/sound.cpp`) was worked out from recordings of PICO-8 0.2.7. It is part of the
block and uses only whole numbers, so states restore it exactly on every device.

## Build and test

    cmake -S . -B build && cmake --build build -j
    ctest --test-dir build
    ./build/yap8c_host build/yap8c_libretro.dylib cart.p8.png   # .so on Linux

The core is `build/yap8c_libretro`, its description `dist/yap8c_libretro.info`.

`Makefile` and `jni/` are for libretro's build machines, which build cores that way
(`make platform=unix`, `osx`, `win`, `ios-arm64` or `tvos-arm64`, and `ndk-build`).
Those machines follow `.gitlab-ci.yml`. `.github/workflows/build.yml` builds every version on GitHub and runs the tests.

### Android

`tools/build_android.sh` builds `build/android/arm64-v8a/yap8c_libretro_android.so`. Copy it to the device, then in
RetroArch choose **Load Core > Install or Restore a Core**.

If `.p8` files don't show up, turn off **Settings > File Browser > Filter Unknown Extensions**. RetroArch learns which
files a core opens from its description file, and installing a core by hand leaves that out. On Android it lives in
RetroArch's private folder, where we can't copy it. Loading the core first doesn't help. For a release, the description
has to be in libretro's own collection (`dist/info` in libretro-super), so RetroArch can download it.
For H700 handhelds with muOS: `tools/build_cube.sh`, then `tools/install_cube.sh`. Builds for Linux on
ARM start with **Spread out heavy frames** on; the others start with it off. If you package yap8c for a slow device with
another processor, build it with `make platform=unix HANDHELD=1` for the same.

### Is it right?

`tools/check.sh` builds yap8c and runs every check in about a minute. Most of them compare it with answers from your own copy of
PICO-8: what functions return and draw, how many cycles they take, how sounds sound, and every picture of whole games. PICO-8
is only run and observed, never disassembled or changed. To run it without a screen and in step, small stand-ins outside of it take the place of the
clock, screen, sound and keys that it gets from the SDL library. Its files, its recorded output and other people's carts must not be
committed. What the repository does have is short results that we measured, such as cycle counts and frame timings, in the code and in a few tests.

[Working on yap8c](docs/development.md) explains the code, the checks, and how to do common changes.

If a game looks or sounds wrong, [tell us](https://github.com/rossmessing/yap8c/issues/new/choose). A recording of it helps most. Make a folder `recordings` in `saves/yap8c`. While it is there,
the core writes down every play: the buttons, the random seed and the saved numbers.

## Controls

The d-pad moves. PICO-8's O button is on RetroPad A and X is on B. The first core option,
**O and X buttons**, swaps them, also while playing. Start opens the pause menu.

## Slowdown

Games slow down where they do in PICO-8, and some are tuned around that. To have less of it, set the core
option **CPU speed** to 2x or 4x. A few games do more work when there is time to spare, so they may behave
differently.

## Saves

What a game saves goes into `yap8c/NAME.p8d.txt` in RetroArch's saves folder, where NAME is the one the
game chose with `cartdata()`. These files are the same as PICO-8's own, so they can be copied from its
`cdata` folder and back. As in PICO-8, games that choose the same name share a file. That is how a
sequel can know what you did in the first game.

**Loading an old save state also brings back what the game had saved by then**, and replaces the file.
*Undo Load State* in RetroArch's menu takes that back until you close the game. RetroArch's own setting
against overwriting saves only covers `.srm` files, which yap8c doesn't use.

A save file that is damaged is renamed to `NAME.p8d.txt.damaged`, and the game goes on with what could
be read. Guests in netplay play with the host's saves, so nothing is saved for them until they restart
the game. RetroArch 1.22 and older don't tell yap8c who is the host, so there the host's progress isn't saved either.

Save states may stop loading after an update of yap8c. Rely on the game's own saves for the long term.

## Two players online

RetroArch's netplay works, also between different kinds of devices. Both need the same version of yap8c and the same cart. While you
are online, the options of the host count for both, and the keyboard doesn't reach the game.

## Known limits

- States only load in the same version of yap8c, but on any device.
- Carts run in a box: whatever goes wrong inside, they can only reach memory of their own. In the worst case a harmful cart could make
  RetroArch hang or close.
- Save states from other people are safe to load, and so is playing online with strangers. yap8c recognises the states it made on this
  device. After loading any other, more is checked until you restart the game, so that it can't hang either. That takes a bit more of the processor. A
  damaged state can make the game start again, and one made to do harm could spoil saved progress, but not reach anything else.
  The file `this-device.key` among the saves is what yap8c recognises its states by. Don't share it. If it's lost, nothing breaks.
- Carts can only read files in their own folder and the folders below it, up to 4 MB each.
- Noise is random, so it matches PICO-8 in loudness and character, not sample by sample.
- Sounds that are not the same sample by sample sound the same or nearly so: at most 1.5 dB off
  in our tests, in sounds that use others as instruments with noise. Over whole games, the difference is no larger than
  what random noise and timing alone make. `stat` sound values can be one tick apart.
- Carts that read the keyboard work, but RetroArch uses many keys itself. Its Game Focus mode
  (Scroll Lock by default) passes them all to the cart.
- RetroArch may open `.p8.png` files as pictures. Turn off Settings > User Interface >
  "Use Built-In Image Viewer" (`builtin_imageviewer_enable = "false"`; muOS already does).
- Games whose save states outgrow 2 MB, such as Drogue, can't be joined online.
- `cstore` changes last only until the game is closed.
- Carts that download others while running (`load("#id")`) show which cart is missing.
- Circle and oval CPU costs are fitted, mostly within a few percent of PICO-8's.
- After loading, frame pacing can differ from PICO-8 by one or a few frames.

## Licence and credits

GPL-3.0-or-later. Includes [z8lua](https://github.com/samhocevar/z8lua) by Sam Hocevar
(Lua, MIT; `fix32.h` and `lpico8lib.c`, WTFPL), modified by `tools/patch_z8lua.py`, which
also says which version we started from.
[Eris](https://github.com/fnuecke/eris) by Florian Nuecke (MIT) is used only by the
benchmark. The random number generator, circles and the unpacking of carts follow
[zepto8](https://github.com/samhocevar/zepto8) by Sam Hocevar (WTFPL). PNG reading is
[LodePNG](https://github.com/lvandeve/lodepng) (zlib licence). PICO-8's font is by Joseph White (zep), who released it as
CC-0. Our table of it comes from [Picante8](https://github.com/MustardOS/picante8).
`src/box/box_core.c` was made with [zig](https://ziglang.org) and wasm2c from
[wabt](https://github.com/WebAssembly/wabt) (Apache 2.0). It holds parts of the C and C++ libraries that come with zig:
wasi-libc with musl, and LLVM's libc++, libc++abi and compiler-rt. Their licences are in `third_party/box_libraries`.
PICO-8 is by Joseph White (zep): <https://www.lexaloffle.com/pico-8.php>
