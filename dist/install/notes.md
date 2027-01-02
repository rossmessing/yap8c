yap8c 0.2 sounds closer to PICO-8, and keeps up better on slow handhelds.

**New in 0.2**
- **Sound**: slides, vibrato, echo and custom instruments now follow PICO-8 in many small cases where 0.1 didn't. We compared 1502 test sounds with PICO-8, and all of them match.
- **Cleaner sound**: RetroArch on muOS added harsh tones, because it converts sound roughly. yap8c now sends sound at the rate the player asks for, so there is nothing left to convert.
- **Fewer short silences on slow handhelds**: big frames are now spread evenly (option "Spread out heavy frames", on from the start on ARM Linux), and on muOS yap8c asks for full clock, as mGBA does there. That uses more battery; you can pick another governor in muOS. If you used 0.1 on muOS, choose yap8c again for your PICO-8 folder, so that this takes effect. If you hear short silences on another system, try a faster processor setting there.
- **Faster**: games that go through long lists with `all()`, as many do, need less work. Tempest's heaviest scene takes less than half as long.
- **Quicker buttons**: games and title screens that run their own loop notice a press 1/30 of a second sooner, as in PICO-8.
- **Less memory**: yap8c asks for half as much as before, which helps on small devices.
- **Options** now say what they do, and there is a form for reporting problems.

**Before you update**
- Save states from 0.1 don't load in 0.2. What games save themselves stays.
- For two players online, both need the same version.

| For | Download |
| --- | --- |
| Windows, 64-bit | `windows-x64` |
| Mac, Apple and Intel processors | `mac` |
| Linux, x86_64 and aarch64 | `linux` |
| Android | `android` |
| H700 handhelds with muOS, such as the RG Cube XX | `muos-h700` |

Unpack it and follow `README.txt` inside. The Mac version isn't signed, so macOS may ask you to allow it. For iPhone, iPad and Apple TV there is nothing to download: they can't add cores by hand.

**Good to know**
- This is a pre-release. It was played on a Retroid Pocket Classic (Android), an RG Cube XX (muOS) and a Mac. On Windows and Linux PCs only automatic tests have run so far.
- Save states may stop loading with the next version, too. Rely on the games' own saves for the long term.
- `SHA256SUMS.txt` has the checksums.

If a game looks, sounds or runs wrong, please open an issue with the game's name and your device.

Not affiliated with or endorsed by Lexaloffle. There are no games in it. To make games, or to browse and play them with Splore, buy [PICO-8](https://www.lexaloffle.com/pico-8.php).
