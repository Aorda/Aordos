# Aordos 2.0

A handheld computer that Arda is building, running his own "OS" on an Arduino. It follows Aordos 1.0 from high school (0.96" mono screen: Pong, Feed Okan, home screen with clock, 2.5 FPS animation player, 3-song buzzer playlist, 4x4 resistor keypad).

**Goals**
1. **A real operating system and a real computer that stands on its own** (decided by Arda, 29 December 2026). It should need a PC or other outside help as little as possible. When something could be done on the PC or on Aordos, choose Aordos.
2. A good handheld: big colour screen, keyboard, battery, 3D-printed case, launcher and apps.
3. Be the first to run Roblox games on an Arduino, using our own engine.

**Hard requirement: it must run on Arduino.** Do not suggest swapping to a Raspberry Pi or similar.

## Read first
- `docs/roblox-plan.md`: the options, the decisions and the stages. **Follow its stages.**
- `docs/open-source-and-budget.md`: what Roblox has published, measured sizes, space rules, first games.
- `docs/engine.md`: the architecture of the 3D engine. **Its numbered rules must not be broken without asking Arda.**
- `docs/engine-api.md`: what games can use, what is different from Roblox, limits and measured speed. Keep it up to date.
- `docs/apps.md`: how to write an Aordos app, and every command apps can use. Keep it up to date: Claude on the GIGA reads it before it writes an app, so mistakes in it become mistakes in apps.
- `docs/internet.md`: Wi-Fi, internet through the cable, secrets, the Claude app, Shortcuts, and how to test them.

This project was planned in another chat. This file and the first two hold everything decided there. The others came later.

## Status (2 Jan 2027)
- The GIGA has arrived and is connected over USB-C. It first showed no lights because the wrong port was used. It is detected and uploads work. Its port was COM3 while a program runs, COM4 in upload mode.
- Arduino CLI 1.6.1 and board package `arduino:mbed_giga` 4.6.0 are installed, with the USB drivers.
- **Aordos boots on the GIGA** (`firmware/aordos`): home screen, Pong and System in Luau, status bar with icons, error screen, automatic restart after a crash. 51 pictures per second. Tested on the board with injected taps and keys, 19 test apps and 9 misbehaving games. Arda played Pong with real fingers and used the Home button at the screen edge: both work well. Not tested yet: the real keyboard, which is not wired.
- Known limit: if even the interrupts stop, only the hardware watchdog restarts the GIGA. Then no reason is shown and it does not count towards safe mode.
- **The 3D engine runs** (`src/engine`): a Roblox-style obstacle course, Sky Steps, in the Worlds app, with a walking character, touch controls, camera, collisions, tweens, events and leaderstats. 122 parts at 50.9 pictures per second. 88 checks against Roblox's behaviour pass on the board. Loose parts fall, tumble and stack; characters fall apart when they die. A script (`tests/pilot`) finished the course. Not tested yet: real fingers in a 3D game.
- **Roblox place files run on the GIGA** (1 January 2027): it reads binary `.rbxl` files itself (`src/engine/place`), with parts, models, joints, tools and scripts. The first one is **Brick Battle** (`games/brick-battle.rbxl`), our own level in the style of the first years of Roblox, made by `tools/roblox-levels/brick_battle.py`: two castles, lava, zombies, sword, rocket and bomb, and everything can be blown up. 50.9 pictures a second while it is calm, mostly 25.5 in a fight, 16.5 in the worst moment. It played itself on the board for a minute without trouble. Next thing to speed up: loose pieces (`physics/loose.cpp`). A made-up level with 2,133 parts ran at 25.5. Tested on the board with injected taps, not with real fingers yet.
- **Roblox's classic levels run on the GIGA with their own scripts** (1 January 2027): Crossroads, Chaos Canyon, Haunted Mansion and Timmy and the Killbots at 25.5 pictures a second, Rocket Arena and Sword Fight in the Dark at 50.9. Roblox published them under the MIT licence; keep `games/CLASSIC-LEVELS.md` and the makers' names with them. Five weapons in Crossroads and Chaos Canyon are only links in the files, so their scripts are ours (`tools/roblox-levels/weapons`). Tested on the board with injected taps, and on the PC by firing every weapon at a dummy (`tests/pc/weapons.luau`). Still missing: sounds, decals, studs, climbing, seats. Files from today's Roblox Studio (zstd) open too, but a modern game would not look or play right yet.
- **Ten large classic levels run too** (2 January 2027), with 5,000 to 13,000 parts: World Headquarters, Pirates Heaven, Lost Thoughts Fortress, Ninjas vs. Samurai, Eagles Castle, Wishing Castle, Four Towers, Roblox HQ 2.0, Vacation Sim and Elemental Lake. Parts became small for that (64 bytes, bodies 96), physics only works where something happens, and the smallest things are left out when a picture takes too long. Two of the twelve large ones are left out: Happy Home has no ground, because it is voxel terrain, and Martian Invasion runs at 12 to 15 pictures a second because of its scripts. `aordos.ps1 test levels` plays all 18 games in Worlds. The next step is worlds that are larger than the memory: see the plan in `docs/streaming.md`.
- **Apps, games, levels and pictures live on the GIGA's built-in chip** (1 January 2027), as files in our 7 MB of it. Rule agreed with Arda: whatever Aordos needs to start or to repair itself stays in the program (core, engine, Home, System, fonts, icons, settings); everything else goes on the chip. The chip holds about 1,116 of 7,168 KB, so there is room for more levels. Tested on the board: 50 sudden restarts while saving harmed no file, damaged files are noticed, and with an empty, damaged or missing chip Aordos starts with Home and System, which says what to do. Not tested: pulling the power cable while saving.
- **The built-in 16 MB chip** has sections: 0-1 MB Wi-Fi's files, 1-6 MB updates over Wi-Fi, 6-7 MB Arduino's settings, **7-14 MB ours**, and Wi-Fi's files once more at the end. **Never write outside 7-14 MB.** `chipRead`, `chipWrite` and `chipErase` in `src/hw/giga.cpp` are the only way to the chip and refuse every other place. Aordos never formats it by itself. The chip is an AT25SF128A. Writing and erasing are our own code in `giga.cpp` (4 KB in 8 ms instead of 48), starting and reading are Arduino's. `do "files others"` gives checksums of the parts that are not ours: `5d280bea` and `1bcee1cc`. They must never change.
- **The second processor (M4) is switched off for good**, with Arda's yes on 31 December 2026 (`aordos.ps1 do "m4 off"`). It used to start by itself at 0x08100000 and run whatever lay there. That blocked uploads: the bootloader hung at "Erase 0%" or at 0x08100000, and only unplugging helped. If uploads ever hang like that again, check `do m4` first.
- **The home screen is a small 3D planet** (`apps/home.luau`), and every app is a building on it. Swipe or arrow keys to walk, tap or Enter to go in, swipe up for all apps, type to find one. The sky follows the clock. Icons are drawn by the GIGA from the same models. If the planet fails, a plain page with all apps takes over. Tested on the board with injected taps and keys. Arda likes the look, so since 1 January 2027 every app is its own place in it: Pong is a glowing table in an arcade, System a workshop with glass tubes that show memory and storage, Worlds has the games as floating islands behind a portal. Labels are flat text on the screen, never on tilted things: Arda found that improper.
- **Feed Okan** (`apps/feed-okan.luau`): Okan is a friend, not a pet. In Aordos 1.0 a black and white picture of him said "I'm hungry" or "I'm happy", depending on when he was last fed. Now you drag food to his mouth, and when he is hungry the whole world loses its colour, as a nod to 1.0. **His photo stays as it is: do not change his face or body, only what is around him.**
- Aordos remembers things without power (`src/core/storage.cpp`), in the last 256 KB of the program memory. So Aordos may use 1,536 KB, not 1,792. `do store` shows its state.
- **Everyday apps** (built in the night to 2 January 2027): Claude, Notes, Files, Code, Desk, Settings and Shortcuts, with a keyboard on the screen, Wi-Fi, timers and messages from the PC. Tested on the board with injected taps and keys, not with real fingers yet. They share `lib/ui.luau`. **The Claude app has not been tried with a real key yet**, only with a made-up server.
- **The program is now 1,338 of the 1,450 KB we allow** (1,536 would fit), because Wi-Fi and encryption need about 270 KB. So anything that can be a file belongs on the chip.
- Worlds larger than the memory (`docs/streaming.md`) are planned, nothing of it is built. Sound waits for the speaker.
- `prototypes/blink` runs on the real board (checked over USB).
- `prototypes/giga-engine-test` runs on the real board: 25.5 fps with 100, 300 and 1000 parts. Arda confirmed the picture is upright (USB ports on the left) and smooth. The copy to the screen is the limit, not the engine. Details in `docs/roblox-plan.md`.
- `prototypes/touch-test` runs on the real board: touch works. Five targets were hit within 26 pixels, and three fingers at once were recorded. Four and five fingers and the outer edges are not tested yet.
- `prototypes/compiler-test` runs on the real board: the GIGA can compile Luau scripts itself, 3,337 lines in 0.2 seconds, for 252 KB of storage.
- BerryBase parts are due 29-31 Dec, the printed case 4-8 Jan. Nothing is wired yet.

## First session, in order
1. Done: get the board powered and detected.
2. Done: `git init`, first commit.
3. Done: install the board package, then build and upload a blink sketch.
4. Done: upload `prototypes/giga-engine-test` and save the numbers in `docs/roblox-plan.md`.
5. Done: a test that shows touch points on the screen.
6. Stage 3, in progress: the C++ core and the first Luau apps.

## Board shows no life
- With working power, the power light is lit. It is marked ON, next to the USB-C port. The Display Shield mounts on the underside of the GIGA, so it does not cover the lights.
- Check the port first: this happened once because the wrong port was used.
- If Windows suddenly reports a faulty USB device while Aordos was running: unplug the GIGA, wait 3 seconds, plug it back in. It happened once when Arda switched on a fan nearby (interference), not because of our program.
- Try a USB-C cable that is known to carry data, plugged straight into the PC, not into a hub. A dead cable gives no light. A charge-only cable gives light, but the PC does not see the board.
- Use the GIGA's USB-C port. **Never connect its USB-A port to a PC**: that port is for plugging in USB devices and can damage the PC. Aordos does not use it.
- When it has power but is not detected: press RST twice quickly. The green light next to BOOT0 should start pulsing, then upload.
- A light that repeats 4 slow and 4 fast red flashes means the program crashed. Press RST twice and upload again.

## Tools (Windows)
**For Aordos itself, use `tools/aordos.ps1`.** It builds, checks the storage limits, uploads, keeps the files on the chip up to date, and talks to the running GIGA:
```
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 run                  # build, upload and sync
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 sync                 # only the files: apps, games, levels, pictures. Enough when the C++ code did not change
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 put my-level.rbxl    # keeps your own app, game or level in the folder "mine" on the chip
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 push my-app.luau     # try an app without uploading
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 do "open pong; wait 500; shot a.png; stat; log"
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 test                 # run after every change to the core. Or only a part: test apps, games, cycles, levels, files
```
- `aordos.ps1 online` lends Aordos the internet of the PC through the cable; inside `do` write `online;` first. `aordos.ps1 notify "text"` shows a message on Aordos.
- **Secrets:** Arda enters the Wi-Fi password and the Claude key, with `tools/wifi.ps1` and `tools/claude-key.ps1`. Never ask for them in the chat, and never write them anywhere.
- A crash note names the task and the addresses on its stack: `restarted after a crash in Desk: error ... in talk 80893d9 80894ab`. `arm-none-eabi-addr2line -f -C -e build/aordos/aordos.ino.elf 80893d9` tells the place, as long as the build is the same.
- When something only fails now and then: count, compare in turns (one setting, the other, and so on), and wait long enough before calling it a failure. Single series were misleading several times.
- `do crash` in Home makes Home use the plain page until the next restart. That is meant to be so.
- `firmware/aordos/tests/physics/run.ps1` tests the physics on the PC. That is a test, not a simulator: Arda does not want a PC version of Aordos.
- Files: `do files` tells how full the chip is, `do "files list"` checks every file, `do "files remove mine/NAME.luau"`, `do "files setup"` formats our part of a new chip, `do "files setup again"` erases all files, also Arda's own ones in `mine`: ask him first, and never put it into a test or script. Plain `files setup` only works when our part of the chip is completely empty. For tests: `files missing` restarts as if there were no chip, `files speed`, `test files`.
- Home and System are in the program, so a change to them needs `run`, not `sync`. `push` shows it at once.
- `aordos.ps1 profile 3` shows where the time goes, by function and by line. `do "time SECONDS"` sets another time, to see the home screen at another time of day.
- Use `shot` to look at the screen yourself before asking Arda. Look closely, and during play: all tests were green while the character's body stood still at the start, because only a picture showed it.
- An answer over USB whose length is a multiple of 64 bytes got stuck in the PC. `hw::usbWrite` now prevents that.
- If the GIGA hangs, opening its port can hang too. Run these commands with a time limit.
- **Protect the display:** after 3 minutes without use the screen turns black and its light goes off (pin PB_12). `do "light off"` switches only the light off and everything keeps running, also after an upload, until a real finger touches the screen: use it for long tests when Arda is away. `do rest` makes it rest at once, `do light` tells whether the light is on. `do "finger X Y"` acts like a real finger and also wakes it; `tap` does not. If it ever stays dark, unplugging brings the light back.
- After three crashes in a row right after starting, Aordos starts in safe mode: a message, no apps, and uploads and `shot` still work.

For the prototypes, use Arduino CLI directly:
```
arduino-cli core update-index
arduino-cli core install arduino:mbed_giga --run-post-install
arduino-cli board list
arduino-cli compile --fqbn arduino:mbed_giga:giga --libraries libraries prototypes/giga-engine-test/giga_engine_test
arduino-cli upload -p COMx --fqbn arduino:mbed_giga:giga prototypes/giga-engine-test/giga_engine_test
arduino-cli monitor -p COMx --config baudrate=115200
```
- `--run-post-install` installs the USB drivers. Windows may ask Arda for permission.
- Only one program can use the serial port. Close monitors before uploading.
- The COM number can change after a double reset. Run `board list` again.
- **Board package:** Arduino's Mbed package for the GIGA reached end of life in July 2026. The newer Zephyr package is stable, but its display support looked incomplete when last checked. Use the Mbed package, installed version **4.6.0**, and do not upgrade it without a reason.

## Working rules
- Arda has made Roblox games since 2011 and knows Luau very well. He last used Arduino in high school. Explain hardware steps plainly, one at a time, and say what he should see.
- He does the physical work. Before anything that could damage parts (battery, wiring, 5 V), tell him what to check and wait.
- Test on the real board early. Say clearly what was tested on the board, in the emulator, or not at all.
- Print storage and memory use after every build. Limits are in `docs/open-source-and-budget.md`.
- Commit after every working step.
- **This repository is public:** https://github.com/Aorda/Aordos. Keep private things out of files and commit messages: email addresses, accounts, orders, notes about people. Push only when Arda asks. `README.md` stays short and says only what was tested; new things made by others go into `THIRD-PARTY.md`.

## Software design
- **The core is C++, all apps are Luau** (decided by Arda, 29 December 2026). Launcher, home screen, Pong, Feed Okan, music and the Roblox app's menus are Luau. The core, the 3D engine and the hardware layer are C++.
- **What goes where:** C++ does anything that touches many pixels or runs thousands of times per frame. Luau decides what happens.
- Roblox games are Luau too. Each runs in its own separate Luau space, with Roblox's API, and cannot touch Aordos.
- A script error or a script that hangs returns to the launcher; it must not crash the device.
- Home and System are built into the program, so Aordos always starts. Other apps are files on the built-in chip.
- **Every app has the same interface:** start, update, draw, input, stop. On stop it gives back all memory.
- **Three layers:** hardware (only place that includes Arduino headers), core with the 3D engine, apps. There is no PC simulator (dropped by Arda, 29 December 2026): everything is built and tested on the GIGA, with screenshots and taps over USB.
- 3D is drawn at 400x240 and doubled to 800x480. Text and menus are drawn at full size.
- **Scripts are compiled on the GIGA** (decided by Arda, 29 December 2026). Apps and games are stored as Luau source text, never as bytecode files: Luau does not check bytecode for damage. Give the compiler about 1 MB of slow memory as its stack, see `prototypes/compiler-test`.
- Games, levels and pictures live on the built-in chip, later also on the microSD card. Everyone reaches files by name through `core/files`; large ones can be read and written piece by piece.
- What Aordos should do without a PC is listed in `docs/roblox-plan.md`, "Aordos stands on its own".
- `libraries/Luau` is Roblox's Luau, slimmed for the GIGA. Rebuild it with its `build-luau.sh`. `libraries/LuauCompiler` is the matching compiler; both must come from the same Luau version.
- Where things are in `firmware/aordos`: `src/hw/giga.cpp` hardware layer, `src/core/shell.cpp` status bar, error screen and switching apps, `src/core/host.cpp` runs one app, `src/core/vm.cpp` one Luau space with its limits (apps and games both use it), `src/core/gfx.cpp` drawing, `src/core/icons.cpp` icons, `src/core/pictures.cpp` and `jpeg.cpp` pictures, `src/core/storage.cpp` what is remembered, `src/core/files.cpp` files on the built-in chip (LittleFS), `src/core/apps.cpp` the list of apps and where they come from, `src/core/stage_api.cpp` 3D for apps, `src/core/keyboard.cpp` the keyboard on the screen, `src/core/alerts.cpp` messages and timers, `src/core/files_api.cpp`, `web.cpp`, `json.cpp`, `system_api.cpp` and `keys_api.cpp` what apps can use, `src/core/zone.cpp` time zone and summer time, `src/hw/net.cpp` Wi-Fi and encryption, `src/hw/keys.cpp` the USB keyboard, `lib/` shared Luau files and certificates, `src/core/dev.cpp` USB commands, `src/engine` the 3D engine, `src/engine/place` reads Roblox files, `apps/` the Luau apps, `games/` the 3D games (`.luau`, with a `.rbxl` beside it for a level), `tests/` apps and games that misbehave on purpose, and the engine's self-test.
- All slow memory is handed out by `src/hw/heap.cpp`, not by Arduino's `SDRAM.malloc`: that one cut the memory into pieces, so a request for 256 KB failed while 3.9 MB was free. `aordos.ps1 do memtest` checks it.
- Aordos runs on its own 512 KB stack in slow memory. Luau can nest 200 calls through C++, which used 231 KB in the tests; with 96 KB the GIGA crashed.
- LittleFS comes ready-made in Arduino's `libmbed.a` (version 2.2). Only `core/files` calls it, always through `call()`: that gives every step a time limit, and catches the library when it wants to stop the whole program because of a damaged chip. That works only once per start: Mbed cannot be stopped from stopping twice, so nothing mounts a damaged chip again.
- One file whose last block is damaged can keep LittleFS from saving anything from the next start on, because it walks through all files to find free blocks. Removing that file cures it; `sync` does this for `system`.
- Fast memory is scarce: about 80 KB stay free with Wi-Fi. Large tables and the finished bytecode belong in slow memory. The three 3D pictures begin at a multiple of 32 KB, so a few bytes more in front of them can cost 32 KB at once. Look at "Fast memory" after each build.
- Luau reports errors by jumping (longjmp). Functions that Luau calls must not hold C++ objects with destructors, such as `std::string`.
- The engine's own calls into Luau (events, waking threads) run without the memory limit, so they cannot fail halfway. See `NoLimit` in `script/scripts.h`.
- Luau compiles games with a list of names that can change (`workspace`, `script`, ...; see `compiler.cpp`). Without it, `workspace.Map` is looked up only once and keeps pointing to the old map.
- `firmware/aordos/tests/pc` runs a game or place file with the real engine on the PC and saves pictures, much quicker than uploading. Like `tests/physics` it is only a test. After a change to the engine, `compare.ps1` plays all levels with the old and the new version and tells which pictures differ.
- The physics is fast on the PC because everything fits into its cache. On the GIGA, each look at another body costs a trip to the slow memory. So measure there, with `profile`.
- `brick-battle-player.luau` plays Brick Battle by itself.
- In functions for Luau, read all optional arguments before pushing anything: a pushed value lands in the place of a missing argument. This went wrong twice.
- Arduino's `memset` and `memcpy` go byte by byte. For large pieces write a loop with 64-bit steps, and keep GCC from turning it back (see the top of `render.cpp`).
- Large see-through shapes belong in `engine.draw(function)`, which draws into the small 3D picture; on the full screen they cost four times as much.
- 3D pictures lie at address 0x30000000, a memory bank that is free only while the M4 core is unused. The same goes for the crash note at 0x3800F000.
- SD card: SdFat, using `SPI1`.

### Input
**Decided 29 December 2026: input is the touchscreen and the built-in keyboard only.** No mouse, at least not at first. Everything in Aordos and its games must work with those two.

All sources become the same kind of event in one queue (key down, key up, pointer move, pointer down, pointer up), which goes to the open app. Inside the Roblox app they become `UserInputService` events.

| Source | Connection | Notes |
|---|---|---|
| M5Stack keyboard | I2C + INT pin | Reports press and release. Main input |
| Touchscreen | built into the shield | Tested, works. Chip GT911 at 0x5D on `Wire1`. Lying down with the USB ports on the left: x = touch y, y = 479 - touch x. Use the library `Arduino_GigaDisplayTouch` 1.1.2 only to start the chip and read the fingers directly, as `prototypes/touch-test` does: the library reports "no fingers" and "nothing new" as the same thing, and has room for 5 fingers while this chip is set up for 10 |

## Hardware
| Part | Notes |
|---|---|
| Arduino GIGA R1 WiFi (ABX00063) | STM32H747, 1 MB RAM + 8 MB SDRAM. **3.3 V logic only** |
| GIGA Display Shield (ASX00039) | 3.97", 800x480, touch, plugs straight onto the GIGA. Mounted rotated 180 degrees in the case, so the GIGA's USB ports are on the left |
| M5Stack Tab5 Keyboard (A164) | 70 keys, I2C address 0x6D, 3.3 V, has an INT pin |
| Adafruit PowerBoost 1000C (2465) | Charges the battery over micro-USB and makes 5 V. **Never power it without a battery connected** |
| LiPo 955465, 3.7 V 5000 mAh | Has protection. **Check polarity with a multimeter before the first connection** |
| Adafruit PAM8302 (2130) + 20 mm 8 ohm speaker | Mono amplifier |
| Adafruit microSD breakout (4682) + 32 GB card | 3.3 V |
| CR2032 in holder | Keeps the clock running |
| Slide switch S6P, 1N4001 diode, 47k resistors | Power switch, USB back-feed protection, battery gauge |

## Planned wiring (untested)
| From | To |
|---|---|
| Keyboard SDA / SCL | D20 / D21 |
| Keyboard INT | any free digital pin |
| Keyboard VCC / GND | 3V3 / GND |
| microSD CLK / SO / SI / CS | D13 / D12 / D11 / D10 |
| microSD 3V / GND | 3V3 / GND |
| Amplifier A+ / A- | DAC0 (A12) / GND |
| Amplifier Vin / GND | 5V / GND |
| Coin cell + / - | VRTC / GND. VRTC is a bare solder pad on the GIGA |
| PowerBoost 5V | 1N4001, then GIGA 5V pin. Stripe towards the GIGA |
| PowerBoost GND | GIGA GND |
| Slide switch | connects PowerBoost EN to GND = off |
| Battery + | 47k, then an analog pin, then 47k to GND. Reads half the battery voltage |

- Plugs on the GIGA side must be low: at most about 6 mm above its headers. Solder wires to cut pieces of pin header; normal jumper plugs are too tall for the case.

### Still to confirm
- **Keyboard connector pinout is unknown.** Read it from M5Stack's schematic, linked on https://docs.m5stack.com/en/tab5/Tab5_Keyboard, before wiring. Do not guess.
- The diode drops the 5 V line by several tenths of a volt. Measure the GIGA's 5V pin under load and check it runs reliably.
- Whether Wi-Fi works well with the antenna in the gap beside the battery.

## Keyboard protocol
In its Normal mode each event is one byte: bit 7 = pressed, bits 6-4 = row (0-4), bits 3-0 = column (0-13).

## Case
Outside 135 x 144.5 x 30.1 mm, two halves, closed by three hooks at the bottom and four M2.5x20 countersunk screws into M2.5 nuts. Modules are held by M2.5x5 screws. Ordered in blue PETG, 100% fill, no supports.

- `case/model.py` is the editable design (Python, CadQuery). Running it writes `front` and `lid` as STEP and STL.
- `check.py` tests for collisions, `swing.py` simulates closing the lid, `overhang.py` checks printability, `render.py` makes pictures. They need cadquery, trimesh, manifold3d and pyvista, and read `front` and `lid`, so run `model.py` first.
- The engraved name uses a Linux font path (DejaVu Sans Mono Bold). On Windows, point `fontPath` in `model.py` at a local font first.
- Two files are ready to print: `Aordos case front.stl` and `Aordos case back.stl`.

### Measure on the real parts
- Screen board: centres of the four corner holes 96 x 70 mm apart
- Keyboard body: 128 x 52 mm, without the clips and pins
- Coin cell holder: at most 36 x 27 x 8 mm. Its size is not published, so this is the least certain part

If something is off, change `case/model.py` and export again.
