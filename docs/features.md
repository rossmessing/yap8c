# What carts can use that the manual doesn't say

Games use what works, documented or not. This is what we know of, where it came from, and whether yap8c has it.
`tools/sweep.sh` looks for more: it sets every bit of every register, prints every text code, asks every `stat()`, and tries over
150 odd ways of writing things, in PICO-8 and in yap8c. **When a new version of PICO-8 comes out, run `ASK=1 tools/sweep.sh`
and `tests/ref/mapmore.p8` against it, and read its [changelog](https://www.lexaloffle.com/dl/docs/pico-8_changelog.txt).**

## In yap8c, and as in PICO-8 0.2.7

| What | Notes |
|---|---|
| `a ~ b` | The same as `^^`. (`a ~= b` compares.) |
| `for i, v in inext, t` | Quicker than `ipairs`. `inext` takes anything that is no number for 0 |
| `//` comments, `!=`, `if (x) do ... end`, `0b101.1`, `a=1b=2`, `s[2]`, `s[-1]` | |
| Metamethods with names of their own | `__and __or __xor __not __shl __shr __lshr __rotl __rotr __idiv __peek __peek2 __peek4`. Lua 5.3's `__band` and so on do nothing |
| `tline(n)` | How many bits of a map position are for less than a pixel: 13 to begin with, 16 for positions in pixels. `tline()` tells. `reset()` leaves it alone |
| `pget()` outside the clip area | 0, also where the screen has something |
| Text that scrolls the screen | Moves only what is in the clip area |
| Text and bitplanes (0x5f5e) | The background and the underline obey them. Letters and outlines don't |
| 0x5f36 | 2: circles of even width. 4: no new line after text. 8: tile 0 is drawn, also for cells beyond the map. 0x10: what 0x5f59 to 0x5f5b hold is read beyond the sprites, map and screen. 0x40: no scrolling. 0x80: text wraps |
| 0x5f38, 0x5f39 | The size of the map that `tline` repeats, as a mask: 12 means bits 8, 2 and 1 of 11 |
| 0x5f54 | Points the sprites elsewhere. The lower half of the map is still read from 0x1000 |
| 0x5f58 to 0x5f5b | How text looks to begin with. The first has a switch (bit 0), the sizes and offsets in the others always count |
| 0x5f5c, 0x5f5d (how held buttons repeat) | The wait is settled when the button goes down, and each repeat settles the next. A change counts from then on. 255 in the first holds the count |
| A one-line `if` in a block in a one-line `if` | `if (a) for i=1,3 do if (b) f() end`: the inner one ends at the `end`, the outer one with the line |
| `extcmd("shutdown")` | Closes the game |
| `stat(12)` to `stat(15)` | Where the pause menu is |
| `poke`, `pset`, `rect`, `rectfill` | Give 0 back |
| `__flip __trace __type _map_display ls dir scoresub` | Answer as in PICO-8 on one screen without files |
| `exit reboot shutdown save folder info` and other commands | Can be called, and do nothing |

## Left out

| What | Why |
|---|---|
| `stat(9)`, `stat(103)`, `stat(106)` | The first says 1000 in our test, the others are long codes that we don't know the meaning of. No game of ours looks |
| `...` outside a function | Holds values of ours. In PICO-8 there are none |
| `set_draw_slice()`, 0x5f36 bit 1 (several screens) | Only for more than one display |
| Text that ends in the middle of a code | PICO-8 reads whatever lies behind it in memory |
| `dget()` before `cartdata()` | PICO-8 stops the cart. Here it gives 0 |
| `mset()` where 0x5f56 or 0x5f54 move the map or the sprites | `mget()` agrees. `peek()` can differ |

## Games worth trying

From the players' [Top 200](https://nerdyteachers.com/PICO-8/Games/Top200/), these of the first 104 have never been through our
checks, by rank. Carts have to be downloaded by hand: Lexaloffle's terms rule out scripts.

Ascent, Buns: Bunny Survivor, Oblivion Eve, Kalikan, Pico Driller, Into Ruins, Pico Dino, Woodworm, Golf Sunday, Shape of
Mind, Air Delivery, Marballs 2, Freezing Knights, The Lost Night, Pico Arcade, Sonic, Build a Jetpack, Pico Checkmate, Trial
of the Sorcerer, Witchcraft TD, 8 Legs to Love, Motion Rec, Guncho, Pigments, Breakout Hero, Shadows of Dunwich, Wobblepaint,
Night Ride, Whiplash Taxi Co, Shelled Shinobi, Picokaiju, Harold's Bad Day, Cab Ride, Dinky Kong, Steel Surge, Cattle Crisis,
Subsurface, Mot's 8-Ball Pool, R-Type, Villager, Starjump, Super Disc Box, Return of the Slimepires, King, Alfonzo's Bowling
Challenge.
