# Roblox's open source and the space budget
Checked 29 December 2026. Sizes are measured from real GIGA firmware builds (compiler 7.3.1). The test engine has since run on the real board, see `roblox-plan.md`; the classic levels have not.

## What Roblox has published
Roblox has 111 public repositories, and Luau has its own organisation. **The engine itself (3D, physics, networking, avatars) is not among them.** Most of the rest is server tooling or libraries written in Luau.

### Use on the GIGA
| Project | Licence | Use |
|---|---|---|
| Luau virtual machine | MIT | Runs the game scripts. Packaged in `libraries/Luau` |

| Luau compiler | MIT | Compiles scripts on the GIGA itself. Tested in `prototypes/compiler-test` |

### Use on the PC while developing, so it costs the GIGA nothing
| Project | Licence | Use |
|---|---|---|
| Luau type checker | MIT | Finds mistakes before scripts reach the board |
| creator-docs | CC BY 4.0, code MIT | The full API as structured files: 649 classes, 522 enums, 49 data types. Generate our API tables, enum numbers and "not supported" errors from it. Credit Roblox |
| Old-Open-Source-Levels | MIT | 31 classic levels as real place files. Test material and first games |
| rbx-test-files | MIT | Small place files for testing our converter |
| Core-Scripts (2018) | Apache 2.0 | Roblox's old camera and movement scripts. Reference for how these should feel. Too big to run as they are |
| rbx-dom (community, not Roblox) | MIT | Complete place-file reader, for when ours is not enough |

### Leave out
- **react-luau, rodux and similar:** they work, but React's core alone is about 600 KB of bytecode, three times our whole engine. Only for a game that cannot do without it.
- **gear, avatar:** "Limited Use" licences. Do not copy from them.
- **cube (3D model generator):** research-only licence and needs a large graphics card.

## Is it too heavy?
No, even with the compiler on board. The sketch has 1,792 KB of usable storage (since 1 January 2027: 1,536 KB, the last 256 KB remember things without power) (1,835,008 bytes; the tables here count in thousands of bytes). Arduino's tool prints more, because it ignores part of the space used by the bootloader.

| Build | Storage | Share |
|---|---|---|
| Arduino's own code + screen | 120 KB | 7% |
| + Luau and the test engine | 321 KB | 17% |
| + Wi-Fi with secure connections | 611 KB | 33% |
| + Luau compiler | about 863 KB (*added up, not built*) | 47% |

**The first real Aordos, 29 December 2026:** 714,060 bytes (697 KB, 39%) with the core, Luau, the compiler, the font (about 100 KB) and three apps. No Wi-Fi and no 3D engine yet. **With the 3D engine and its first game, the same evening:** 853,868 bytes (834 KB, 47%). The build tool reports 397 KB for Luau and its compiler; the C++ runtime they pull in adds roughly 50 KB more.

**Since 1 January 2027 the program holds only what Aordos needs to start or to repair itself:** 1,038,124 bytes (1,014 KB, 66% of 1,536 KB). Before, it was 1,207,252 bytes (1,179 KB) with all games and pictures in it. 207 KB moved to the chip; files, and the commands and tests for them, cost about 42 KB.

| On the built-in chip (2 January 2027) | Size |
|---|---|
| 17 classic and own levels, packed | 643 KB |
| 3 apps, and the texts of 18 games | 84 KB |
| 4 pictures | 21 KB |
| All 43 files, as the chip counts them (whole blocks of 4 KB) | 880 of 7,168 KB |

**With Wi-Fi, encrypted connections and the everyday apps, 2 January 2027:** 1,367,564 bytes (1,336 KB, 87% of 1,536 KB). Wi-Fi and encryption alone are about 270 KB. About 110 KB are left before the limit, so new things belong on the chip. All files of Aordos are 901 KB there.

**Speed of files on the chip** (measured with `do "files speed"`): 1 MB is loaded in 0.19 s. Saving 1 MB takes 2.5 s where the chip is still empty and about 20 s where older files were, because the chip needs 68 ms to erase 4 KB. So plan 5 to 40 s for a level of 2 MB, *worked out, not tried*. Before 1 January 2027 it was 13.4 and 30.8 s for 1 MB. Details in `prototypes/chip-test/README.md`. With 50 files in one folder a small save now and then takes up to 1.5 s, because LittleFS then tidies up the list of the folder.

Luau and the test engine together add **201 KB, 11%**. The 3D engine and Roblox-style objects are only about 10 KB of that. A real engine will be bigger: plan for 150 KB more for physics, sound, UI and more of the API (*estimate*).

### What made it small
| Change | Effect |
|---|---|
| Compile scripts on the PC, not on the GIGA (given up on purpose, see below) | storage 659 KB to 218 KB in the emulator build |
| Smaller memory pages inside Luau | idle memory 258 KB to 66 KB |
| Same, with the 300-part scene running | peak memory 472 KB to 120 KB |

The picture stayed identical, pixel for pixel.

### Compiling on the GIGA: measured on the real board
Measured 29 December 2026 with `prototypes/compiler-test`. **Decided by Arda the same day: Aordos compiles its own scripts.**

- **Storage:** 252 KB more. The table above compares early emulator builds, where the difference was larger.
- **Time:** 7 ms for our test scene, 66 ms for 865 lines, 218 ms for 3,337 lines.
- **Memory while compiling:** 56 KB for the test scene, up to 1.4 MB for 3,337 lines. It is slow memory and is given back afterwards. Permanent cost: under 2 KB.
- **Safety:** broken scripts, extreme nesting and running out of memory all ended in a normal error on the board. The compiler needs about 1 MB of slow memory as its stack for the worst case.
- **Bytecode files are the riskier choice:** Luau does not check bytecode when loading it, so a damaged file could crash the device. It also goes stale when Luau's format changes. Source text has neither problem.
- With it, Luau and the test engine take about 453 KB, so the limit below went up from 400 to 650 KB.

### Fast memory is the real limit
The GIGA has 8 MB of slow memory and about 524 KB of main fast memory. The 3D picture and its depth buffer need 375 KB of fast memory. The picture now sits in a second fast bank (288 KB) that is free while the M4 core is unused. That leaves about 255 KB of main fast memory with Wi-Fi included. Without this change it would be too tight.

### Rules to keep it light
1. Set limits now: engine and Luau with its compiler 650 KB of storage, all of Aordos 1,200 KB, since 2 January 2027 1,450 KB, because the Wi-Fi has to be in the program. Print both in every build and fail the build when they are passed.
2. Games, levels, pictures, sounds and all apps except Home and System live on the built-in chip, later also on the memory card, never in the program.
3. Scripts are stored as Luau source text and compiled on the GIGA. No bytecode files on the chip or the card.
4. Add a Roblox feature only when a chosen game needs it.
5. Luau's memory lives in slow memory. Only the picture, depth buffer and hot loops get fast memory.
6. The Roblox app frees everything when it closes.

## Classic levels: our first games
`tools/roblox-levels` reads these files and drew four of them on the emulated chip. See `classic-levels.png`.

| Level | Parts drawn | Work for one overview picture | Rough speed (*estimate*) |
|---|---|---|---|
| Sword Fight in the Dark | 195 | 1.9 million instructions | 85 fps |
| Crossroads | 1,756 | 7.5 million | 21 fps |
| Rocket Arena | 1,790 | 8.8 million | 18 fps |
| Chaos Canyon | 2,063 | 11.5 million | 14 fps |

These views show nearly the whole map, the worst case. During play less is visible. The speed assumes real memory delays cut the chip to a third of its ideal speed. The real board did about twice as well in the engine test, but the copy to the screen is not counted here. With today's copy, expect 25.5 fps for the lightest level and about 17 fps for the heavier ones (*estimate*).

- **Start with Sword Fight in the Dark:** few parts and 21 KB of scripts. Rocket Fight Advanced is smaller still (88 parts).
- **Crossroads is the one to show people.**
- Since 1 January 2027 the GIGA reads place files itself and has the weapons, characters and old API calls that such levels use, tested with our own level Brick Battle. A made-up level with 2,133 parts ran at a steady 25.5 fps on the board. All 30 levels (without Ro-Quake) were downloaded with Arda's OK on 1 January 2027 and tried on the PC: 18 loaded at first, and since 2 January 2027 all 30 do. 16 come with Aordos, see `firmware/aordos/games/CLASSIC-LEVELS.md`. Glass Houses, Pinball Wizards and Rocket Fight Advanced also run without script errors. There is room for them on the built-in chip now: a packed level takes 6 to 109 KB.
- Not handled yet: textures, studs, meshes, sounds and partly see-through parts.
- The repository is MIT licensed by Roblox. Its readme allows using the material in any project. Some levels were made by community members, so credit the author and Roblox. Skip "Ro-Quake DM17", which recreates a map from another company's game.

## Sources
- https://github.com/orgs/Roblox/repositories
- https://github.com/luau-lang/luau
- https://github.com/Roblox/Old-Open-Source-Levels
- https://github.com/Roblox/creator-docs
- https://github.com/arduino/ArduinoCore-mbed
- Place file format: https://dom.rojo.space/binary.html
