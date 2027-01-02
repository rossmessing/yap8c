# Working on yap8c

How the core is built, how we find out whether it behaves like PICO-8, and what to do for common changes.
`README.md` is for players. This is for whoever changes the code.

## In five minutes

    tools/check.sh          # builds, and runs every check there is, in about a minute
    tools/check.sh tests    # only the tests that need nothing but this repository

Three rules explain most of what looks odd:

1. **PICO-8 is the specification.** When the manual, other emulators and PICO-8 0.2.7 disagree, PICO-8 is right, including
   its mistakes. We run it and look at what it does. We never take it apart or change it. Its files, its recorded
   output (text, pictures, sound) and other people's carts stay out of the repository, in `build/`. What we learned from it is in
   the code, as numbers and rules. A few tests, and `tools/timing_check.p8`, hold short results measured in PICO-8 to compare with.
2. **The whole machine is one block of memory.** Anything that affects what the player sees or hears next has to be in it,
   or save states, rewind, run-ahead and netplay go wrong.
3. **Time is counted, not measured.** Every instruction and every call costs as many virtual cycles as in PICO-8. The same
   buttons give the same pictures on any device, at any speed.

## The core

### What is where

| File | What it does |
| --- | --- |
| `src/libretro/libretro.cpp` | RetroArch's side: options, buttons, keyboard, files of saves, recordings, netplay guests, and sound at 44100 Hz instead of PICO-8's 22050, as some devices (muOS) repeat samples to get there, which sounds harsh |
| `src/machine.*` | The machine: loading a cart, running a frame, the pause menu, states, changing carts |
| `src/timing.h` | What PICO-8's own main loop costs, and when a frame counts as slow |
| `src/arena.*` | Memory inside the block. Lua gets all of its memory here |
| `src/box/` | The box that the machine runs in for players: see below |
| `src/relocate.*` | Makes a state fit another address: walks everything Lua has and rewrites the pointers |
| `src/api.cpp` | Functions for carts: coroutines, tables, memory, random numbers, strings |
| `src/api_draw.cpp` | Functions for carts: drawing, map, input, system. Reads the arguments and charges the cycles |
| `src/draw.*`, `src/text.cpp` | Drawing into PICO-8's memory. Know nothing about Lua, and return what the drawing costs |
| `src/sound.*` | Sound and music, all in whole numbers |
| `src/cart.*`, `src/files.*` | Reading `.p8` and `.p8.png`; the few things done with files |
| `src/play.h` | Recordings of a play: buttons, random seed, saved numbers |
| `third_party/z8lua` | Lua with PICO-8's syntax and numbers, changed a lot by us (below) |

### One frame

RetroArch calls `retro_run()` 60 times a second. It hands the buttons to `Machine::tick()`, which does two things.

`run()` lets the cart go on. The cart runs in a coroutine, followed by a small Lua loop of ours (`LOOP` in `machine.cpp`)
that calls `_update` and `_draw`. Each instruction adds to `g->cpu`. When that reaches the budget for the frame, Lua stops
the cart in the middle of whatever it was doing, and `run()` continues it at a later tick. That is how slowdown works: a
frame that costs 1.3 budgets takes two frames' time, as in PICO-8, however fast the device is. Long calls written in C++
(such as `print` with a long text) can be interrupted too, which is why some of them have a part that continues.

`listen()` makes 1/60 s of sound, 367 or 368 samples. Sound goes in steps of 183 samples ("ticks" in PICO-8's words), so the
block remembers what is left of the current step.

A 30 fps cart gets a new picture every second tick. When a frame has just run over, or did a moment ago, the picture waits for
the end of its time (`late`, `unshown`), because PICO-8 shows it then.

### The block

`Core` in `machine.h` is the start of an 8 MB block, followed by Lua's memory. A save state is a copy of the part in use.
Loading into the same block is a copy back, which rewind and run-ahead do every frame. Loading anywhere else goes through
`relocate()`. So:

- New state goes into `Core` (or a struct in it), never into a static or a member of `Machine`. What `Machine` keeps itself
  can be worked out again, or is about files.
- When a field changes its meaning, raise the first number in `layout()` in `machine.cpp`. Old states are then refused with a
  message, which is fine: we don't promise that they survive updates.
- A C function that Lua's memory can point at must be known to `relocate()`. Global functions are found by themselves. Others
  go into `api_hidden` in `api.cpp`.
- No `std::string` or `std::vector` in `Core`, and no clock, address or uninitialised memory in what a cart can see.
- States may come from another machine or a damaged file. `restore()` refuses what it can tell. Lengths and indexes read
  from the block must not be used outside of it.

### The box

What players get is not this machine as compiled C++, but the same sources made into C code that can't reach anything outside one
array: `tools/make_box.py` compiles them to WebAssembly with zig, turns that into C with wasm2c (from `wabt`), and writes
`src/box/box_core.c`. **Run it after every change** to the machine, Lua or `src/box/guest.cpp`, and commit the result: the machines
that build the core for others don't have these tools. `check.sh boxed` fails when it was forgotten, and GitHub makes it again and
compares. That only works with the versions of zig and wabt that `make_box.py` names. If you can't run it, leave
`src/box` alone and say so in the pull request.

A save state can hold any wrong address or number, and people share them. In the box the worst it can do is wreck the box:

- Every address is checked. A strip behind the box takes in the fixed parts of addresses, so that the fields of an object need one check.
- Functions can only be called by their number in a table, and with the right arguments.
- Loops and functions that call themselves have limits, far above what games need (`BOX_STEPS`, `BOX_DEPTH`).
- When any of that fails, `box.cpp` empties the box and starts the cart again.

The checks take time, and most players never load a state from elsewhere. So the code is there twice, with checks (`box_core.c`) and
with one (`box_fast.c`, the same file with other macros), working on the same memory. Games run in the quick one. There a wrong
address isn't noticed, but its upper bits are cut off, so it stays in the box (`BOX_AT`). Loops and depth have no limits there, so
a cart that finds a mistake of ours could hang or crash the player's RetroArch, but not take it over. `Box::restore()` changes to
the one with checks before it looks at a state that wasn't made here, and only a restart of the cart changes back.

A state from here has a stamp (`stamp.h`) made from its contents and a secret that each device keeps in `this-device.key`, next to the
saves. States that come out of a game with checks get none. Online there are none either, because both sides' states have to be equal.
For run-ahead, RetroArch says that the states never left it, so instead of a stamp of the contents a fixed number made from the
secret is enough. `tests/box.cpp` has all these cases.

`box.cpp` is the outside. **Whatever it gets from inside can be a lie**, so it copies and checks each size, address and name. Its
functions that the inside can call (`host_...`) are all there is: a file beside the cart, saved numbers, the clock.

States are the block as it is. Inside, everything has the same address on every device, so no address needs to be changed.
The plain machine is what the tools and most tests use, and is quicker to work with. `tools/check_boxed.sh` makes sure that both do
the same in every cart, and loads damaged states. The box takes about a third more time with checks, and a fifth in the quick one. What follows about addresses is about the plain machine.

### Two players online

RetroArch's netplay runs the game on both sides, sends only the buttons, and goes back a few frames when the other player's come
late. Every 600 frames it compares a checksum of both states. When they differ it sends all of it again, and presses get lost. So
the states have to be **the same byte by byte**, also between a phone and a PC:

- The block asks for the same address everywhere (`HOME`). States for netplay have numbers where pointers to code would be
  (`Machine::number`). Loading such a state at another address works too, through `relocate()`.
- Nothing may leave a part of an old address behind. That's why numbers and types in Lua fill 8 bytes, why the arena clears small
  pieces, and why what is above `arena.high` is always zero.
- What differs between two devices comes from the state while they are online: options, clock, time zone, the seed of the next
  cart. The keyboard is ignored. See `s_online` in `libretro.cpp`.

`tools/check_twins.sh` makes sure of the first two for every cart, with `vm` or `intel` also between different systems.
`tools/netplay.py` lets two real RetroArches play together, with delays, on a Mac.

### Lua

`third_party/z8lua` is Sam Hocevar's z8lua, compiled as C++, with our changes: cycle costs (`yap8c_cost.h`), stopping at any
instruction, hashing by place in the block instead of address, numbers that behave like PICO-8's. **Every change goes in twice**:
in the file, and in `tools/patch_z8lua.py`, which makes the same change to a fresh copy. It names the version that we started
from, and `patch_z8lua.py --check`, which GitHub runs too, makes sure that the two agree.

### Saves

`cartdata()` gives a cart 256 bytes in its memory. They are in the block, so states carry them. Changes go to
`saves/yap8c/NAME.p8d.txt` about a second later, through `find_saved` and `keep_saved`, which `libretro.cpp` provides. The
README tells what players notice of this.

## How we know that it is right

There are eight questions, each with its own tools.

| Question | Asked with | Answers | Checked by |
| --- | --- | --- | --- |
| Does one function do the same? | Small carts that print results (`tests/ref`), random ones (`fuzz.py`) | Text | `check_probes.sh`, `check_draw.sh`, `fuzz.py` |
| Does it take as long? | Carts that time things with `stat(1)` (`calibrate.py`), and all kinds of slow main loops | Cycles; how long each picture stays | `check_costs.sh`, `check_pace.py`, the `timing` and `start` tests |
| Does it sound the same? | Carts that export their sounds (`sound_carts.py`), or call `sfx()` and `music()` as games do (`live_carts.py`) | Samples; `stat()` at every frame | `check_sound.sh` |
| Is it right to the tick, when sounds follow or interrupt each other? | Small carts (`tests/heard`) | Samples | `exact_sound.py` |
| Do whole games sound the same? | The same recordings of plays, once more with sound | Loudness of 24 bands of frequencies, 21 times a second | `replay_sound.py --again` |
| Do whole games play the same? | Recordings of plays, or made-up presses (`replay.py`) | A number for every new picture | `replay.py --again` |
| Do two devices stay together? | Two processes (`twin.cpp`), two RetroArches (`netplay.py`) | None needed: both have to agree | `check_twins.sh` |
| Can a save state do harm? | Damaged states, in the box (`boxed.cpp`) | None needed: the program survives | `check_boxed.sh` |
| Is there something that nobody wrote down? | Every register bit, text code, `stat()` and odd syntax (`sweep_carts.py`, `syntax_carts.py`). [What we know of](features.md) | Text | `sweep.sh` |
| Can a cart do harm? | Carts made to (`tests/hostile.cpp`), and made-up or damaged ones (`fuzz.cpp`) with the compiler's memory checks | None needed: no crash, no frame that takes seconds | `check_fuzz.sh` |

`check_fuzz.sh SEED SECONDS` looks further than the usual run. It notices writes around a cart's memory and anything the compiler's
checks see, but not a read that goes a little too far within the machine's block.

Then there is what PICO-8 can't tell us, in `tests/`, run by `ctest`:

| Test | What it makes sure of |
| --- | --- |
| `state`, `process` | A state goes on in the same way, also in another process, and stays the same byte by byte |
| `record` | A recorded play goes the same way again, with states loaded in between |
| `hostile` | Carts, files and states that try to crash or freeze the core can't |
| `arena` | Memory pieces never overlap, and are used again |
| `keys`, `saves` | RetroArch's side, played by a small stand-in: keyboard, restart, files of saves, online play |
| `box` | Only states made on this device run without checks |
| `num` | Arithmetic |
| `held`, `start`, `timing` | Buttons that stay down; the start; pacing. The expected answers are PICO-8's |

### Asking PICO-8

You need your own copy. `tools/vm_setup.sh` makes a small Linux machine (on a Mac with an ARM processor) and puts nothing of
PICO-8 anywhere else. In it PICO-8 runs without a screen, together with `sdl_watch.c`. That one stands in for
parts of the SDL library, outside of PICO-8's own program: it replaces the clock with a counted one, so that answers don't depend on how busy the computer is, and PICO-8 doesn't have to wait. It writes down each new
picture as a number, and presses keys.

| To ask | Use | Answers go to |
| --- | --- | --- |
| Carts in `tests/ref`, and costs | `tools/ask.sh [NAME...]` | `build/probes/NAME.ref` |
| Sound | `tools/ask_sound.sh NAME...` | `build/snd/ref` |
| Carts in `tests/heard` | `tools/exact_sound.py --ask [NAME...]` | `build/snd/heard` |
| Pacing | `tools/check_pace.py --ask` | `build/pace` |
| A game | `tools/replay.py FILE`, or `--made-up CART` | `build/replay/NAME.their` |
| The sound of games already asked | `tools/replay_sound.py --ask [NAME...]` | `build/replay/sound` |
| Any cart in a folder under `build/` | `tools/vm_steady.sh DIR OUT NAME...` | `OUT/NAME.ref` |

Answers are kept, so checking takes seconds and needs no PICO-8. `ask.sh` without names asks only what is new or has changed.
**The answers took hours to collect, and `build/` is a folder that people delete.** `tools/keep_answers.sh` packs them into
`reference/`, which git ignores.

`tools/cube_*.sh` do some of this on an H700 handheld with muOS. That is slower, but it is the only way to see real time:
`sdl_real.c` writes down when PICO-8 really shows its pictures, `coretime.cpp` the same for a core.

### What makes a check worth having

Each of these was learned the hard way:

- **It has to fail.** A check that prints numbers for someone to read finds nothing. Each one here ends with an exit code. Known
  differences are listed in the check itself, with their number, so that one more is noticed. When you improve something,
  lower the number.
- **Not checked is not the same as right.** A missing or outdated answer counts as wrong, and `check.sh` says NOT CHECKED when
  there are none at all. The costs of drawing once went unchecked for two days, because the cart was too large for PICO-8 and
  its error message was taken for an answer.
- **Look at what PICO-8 said** the first time you ask. `program too large`, a `runtime error` halfway, or an answer that stops
  early all look like answers.
- **Compare bytes.** `diff` without `-a` says "binary files differ" once there is a special character, and that counts as no lines.
- **Break something and see who notices.** After adding a check, plant the fault that it is for. When we first did that with
  eight faults, one got past everything: which channel `sfx()` takes. That led to a real difference in music.
- **Random is not wrong.** Noise differs from play to play in PICO-8 too. `yap8c_sfx` with `HEARD=1` therefore compares the
  difference with that between runs of our own.

### Tracking down a difference

1. *A game looks wrong*: record it. Make a folder `recordings` in `saves/yap8c`, play, and run `tools/replay.py FILE`. It tells
   the first picture that differs and makes an image of both (`build/replay/NAME.ppm`). `AT=ours,theirs` shows another place.
2. *It is one function*: write a cart that prints what it does with many values, run it in both, compare. When it is
   worth keeping, put it into `tests/ref` and run `tools/ask.sh NAME`.
3. *You don't know where to look*: `tools/fuzz.py --kinds api` writes random carts, and cuts each difference down to a line or
   two. The kinds are the functions called `k_...` in it.
4. *It runs too fast or too slow*: `stat(1)` around the suspect, in both. Costs belong next to the function that has them.
5. *A sound*: `build/yap8c_sfx CART.p8 REF_PREFIX -v N` shows the ticks that differ. `live_carts.py` has carts for
   what `sfx()` and `music()` do as a game runs. For a whole game, `tools/replay_sound.py NAME` says at which seconds it sounds
   different, and `CHANNELS=1` makes `yap8c_replay` print what each channel plays there. Cut that down to a cart of a few notes, best
   with the sawtooth wave, and put it into `tests/heard`. After an improvement in games, run `tools/replay_sound.py --keep`.

One picture more or less, or one that comes a frame later, is usually pacing and not drawing. Known ones are in the README, under
"Known limits".

## Common changes

**Change what a function does.** Find it by its name in the table at the end of `api.cpp` or `api_draw.cpp`. Ask PICO-8 first,
with a cart in `tests/ref`. Then change it, and run `tools/check.sh`.

**The test `prints` fails.** `tests/prints.txt` has a few numbers for each cart in `tests/scenes` and `tests/ref`, made from the
pictures, the sound and the text. They say what yap8c did before, not what is right, so that a change is noticed by people
without PICO-8 too. If you meant to change something, say so in the pull request. Someone who has PICO-8 checks it there (`check.sh`), and
then writes down the new numbers with `tools/prints.sh`.

**Change code without changing what it does.** `tools/same_as.sh` plays every recording with the last commit and with your
version, and compares every picture. It also notices changes that `replay.py --again` lets pass because PICO-8 differs there.
Carts that use tables as keys, such as POOM, go through them in the order of their addresses. They change when `Core` gets larger.

**Add something to the machine's state.** Put it into `Core`, set it in `boot()`, raise the revision in `layout()`. If it holds
pointers, teach `relocate()`. Then run the `state`, `process` and `record` tests.

**Add an option.** Two places in `libretro.cpp`: `retro_set_environment()` and `read_options()`. Options are for taste and slow
devices. When PICO-8 behaves in one way, we do too, without an option.

**Make it faster.** `yap8c_bench` times states and the Lua loop. `yap8c_ticktime TICKS CART...` times whole ticks, and
`yap8c_coretime` compares cores in real time. Measure on a handheld: the Mac is too fast to show anything. `yap8c_hash` must give
the same numbers on every computer.

**A new version of PICO-8.** Unpack it to `build/ref/pico-8` and delete nothing. Run `tools/timing_check.p8` in it first,
then `tools/ask.sh` with all names. It tells for each how much is "not as before".

## Building for devices

| For | Command |
| --- | --- |
| This computer | `cmake -S . -B build && cmake --build build -j` |
| This Mac's RetroArch | `tools/install_mac.sh CART` (tries the core with CART first) |
| Android | `tools/build_android.sh`, then install the file in RetroArch |
| H700 handhelds | `tools/build_cube.sh`, then `tools/install_cube.sh` |
| Everything, as for a release | GitHub does it after every push (`.github/workflows/build.yml`) and runs the tests |

`Makefile` and `jni/` are for libretro's build machines. A new file in `src/` is found by them, but has to be added to
`CMakeLists.txt`.

### Branches

Work happens on `work`. `main` is what players get: libretro's servers build whatever is pushed there, and RetroArch's updater hands it out.
A change to the core's code also makes save states of the version before stop loading, and two players online need the same version.
So changes reach `main` a batch at a time, after every check has passed.

### Making a release

1. Raise the version in `dist/yap8c_libretro.info` and in `libretro.cpp` (`library_version`), and rewrite `dist/install/notes.md`.
2. Push, and try the zips that GitHub made (`package`, in the run under Actions). `tools/package.sh` makes them, with the texts in `dist/install`.
3. Push a tag with that version, such as `v0.1`. GitHub builds everything again, runs the tests and makes a **draft** release, as a pre-release.
4. Look at the draft, then press Publish.

The downloads for Linux and muOS are made with zig, so that they start on old systems too. The `portable-runs` job tries them on Debian 10.

## All the tools

Each file starts with what it does and how to call it. The programs marked * are built along with the core, as `build/yap8c_NAME`.

- **Run a cart**: `run`* (prints what the cart prints), `host` in `tests/`* (a tiny RetroArch, which saves and loads all the time),
  `replay`* (a recording), `check_carts.sh` (a whole folder)
- **Compare with PICO-8**: `check*.sh`, `check_pace.py`, `ask.sh`, `ask_sound.sh`, `replay.py`, `fuzz.py`, `sweep`*, `syntax_carts.py`, `calibrate.py`, `sfx`*, `exact_sound.py`, `replay_sound.py`, `heard`* (how different two recordings sound),
  `sound_carts.py`, `live_carts.py`, `live_compare.py`, `probe.sh`, `same_order.sh`, `compare_draw.py`, `timing_check.p8`
- **Compare with ourselves**: `same_as.sh`, `twin`* and `check_twins.sh`, `netplay.py`, `fuzz`* and `check_fuzz.sh`, `hash`* (other computers), `spread`* (the option for slow devices)
- **Compare cores**: `cores`* (any PICO-8 core), `watch`* and `frames`* (their pictures), `seeded.py` and `cpu_carts.py` (carts that go
  the same way everywhere), `tally.py`
- **Look at pictures**: `film.py`, `pairs.py`, `pairs.sh`
- **Speed**: `bench`*, `ticktime`*, `coretime`*
- **PICO-8's surroundings**: `vm_setup.sh`, `vm_steady.sh`, `sdl_watch.c`, `sdl_tap.c`, `sdl_real.c`, `cube_*.sh`

## What is still missing

- The sound of games is compared by loudness of frequencies, as noise is random and PICO-8 starts sounds a tick sooner or later.
  What it can't tell apart: a different noise of the same colour, and which of two sounds began first.
- The mouse, the keyboard, and buttons read from memory are not replayed.
- Costs of circles and ovals are fitted, not understood.
- Nothing checks speed. A change that makes the core twice as slow would only be noticed on a handheld.
- The checks that need PICO-8's answers run only where the answers are. GitHub runs `tests/`, made-up carts
  (`check_fuzz.sh`) and damaged states (`check_boxed.sh`). The test `prints` stands in for the rest.
