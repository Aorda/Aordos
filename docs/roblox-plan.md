# Roblox on Aordos: options and plan
Written 29 December 2026. Numbers marked *estimate* have not been measured on real hardware. Frame rates were measured on the real GIGA the same day.

## Goal
Be the first to get Roblox running on an Arduino, and build Aordos from day one so this stays possible.

"Roblox on Arduino" can mean three different things. They need different hardware and carry different risks:

| | What runs | Where | Verdict |
|---|---|---|---|
| A | Tesvi's own Roblox games, on an engine we write | GIGA, natively | **Main goal.** Test engine runs on the real board |
| B | Aordos joins a live Roblox server of our own game | GIGA + a small relay | **Second goal.** Allowed by Roblox's normal tools |
| C | The real Roblox app | Arduino UNO Q (runs Linux) | **Later experiment.** Possible on paper, account risk |

Two more options:
- **D, streaming:** the real Roblox runs on a PC and Aordos shows the picture and sends the input. Useful, but it is remote play, not Roblox on Arduino.
- **E, the real Roblox app on the GIGA itself:** not possible in any playable sense. See below.

## Why the real app cannot run on the GIGA
"If it runs on Linux, it can run anywhere" is true for programs whose source we have. Roblox is closed source.
- **Memory:** Roblox's own browser version is allowed up to 2 GB. The GIGA has 8 MB plus 1 MB, over 200 times less.
- **Graphics:** the app needs a 3D graphics chip. The GIGA has none.
- **Emulation with a memory card as RAM:** in theory this would eventually produce a frame, but starting up would take days or longer (*estimate*). The online server would drop the connection long before that.

Doom and Quake reached odd devices because their source code is public. For Roblox, the public part is **Luau**, its programming language (MIT licence). That is our way in.

## Option A: our own engine on the GIGA
Write a small engine that understands Luau and the parts of Roblox's API our games use: `Instance`, `Part`, `Vector3`, `CFrame`, `Color3`, `RunService`, `task`, input. Roblox place files are converted into a compact form, on the GIGA itself if possible.

### Tested on 29 December 2026
In an emulator of the GIGA's processor type (Cortex-M7), with the official Luau source. Code in `prototypes/roblox-engine-test`.

| Check | Result |
|---|---|
| Luau runs scripts on this chip type | Yes |
| Complete GIGA firmware with screen, Luau and test engine | 321 KB of about 1,835 KB |
| Same, plus Wi-Fi | 611 KB |
| Memory for Luau with the 300-part scene | 120 KB peak |
| Real Roblox levels load and draw | Yes, four classic ones |
| 300-part scene, 400x240 | 2.5 million instructions per frame |
| 1000-part scene, 400x240 | 6.2 million instructions per frame |

### Measured on the real GIGA, 29 December 2026
`prototypes/giga-engine-test` on the GIGA R1 with the Display Shield, board package 4.6.0. Four rounds of 150 frames each; the numbers repeated within 0.1 fps.

| Scene | Frames per second | Script | 3D | To screen, including the wait | Script + 3D alone | Luau memory, peak |
|---|---|---|---|---|---|---|
| 100 parts | **25.5** | 0.7 ms | 3.7 ms | 34.8 ms | 4.4 ms (228 fps) | 104 KB |
| 300 parts | **25.5** | 0.7 ms | 6.7 ms | 31.9 ms | 7.4 ms (135 fps) | 120 KB |
| 1000 parts | **25.4** | 0.7 ms | 18.6 ms | 20.0 ms | 19.3 ms (52 fps) | 134 KB |

- **The engine is about twice as fast as we estimated** (60 fps for 300 parts, 25 for 1000).
- **The screen step is the limit.** Arduino's display settings refresh the screen 50.9 times a second (worked out from the library's timing values), and each picture waits for a refresh. All three scenes miss the first refresh and take the second: 2 x 19.6 ms = 25.5 fps. With this wait the only possible speeds are 50.9, 25.5, 17.0, 12.7 fps and so on. The 1000-part scene has at most about 5 ms to spare before it drops to 17 fps.
- Doubling the picture and copying it to the screen memory therefore takes roughly 15-20 ms (*worked out from the table, not measured separately*).
- To reach 50.9 fps, script, 3D and copy together must fit in 19.6 ms. For 300 parts the copy must drop to about 12 ms. For 1000 parts it would have to run in the background while the next picture is drawn, and even then it is tight. **Solved the same day:** when the picture is stored in the screen's own order, only the enlarging is left, and the graphics unit can copy strips of doubled lines. That takes 5.5 ms with the processor busy for 1.2 ms (`prototypes/copy-test`).
- Arda checked the screen: the picture is upright and smooth with the GIGA's USB ports on the left, as in the case. So `FLIP` stays 0.
- Not included: sound, physics, networking.

For comparison, Quake already runs at 27 fps on an Arduino Nano Matter, a slower board with 256 KB of RAM.

### Hard parts
- **Physics.** Start with anchored parts, simple character movement and box collisions. Do not attempt full Roblox physics.
- **Meshes, textures, lighting, UI.** Add only what the chosen game needs.
- **API size.** Port one simple game of ours, not "Roblox". Every missing feature should give a clear error.

## Option B: play in a live Roblox server
Our own game runs normally on Roblox. Its server script sends the positions of nearby objects to a relay; Aordos draws them with the option A engine and sends its input back. Other players see the Aordos player as a character controlled by the server script.

- Uses `HttpService`, which Roblox allows for calling your own external server. No modified app, no Roblox login on the Arduino.
- Limit: 500 requests per minute per game server, about 8 per second. Send everything in one request each time and smooth the movement in between. Expect a delay of a few tenths of a second (*estimate*).
- WebSockets would be better, but in live games they were still limited to Studio when checked. Watch for this to change.
- The relay needs HTTPS. A Cloudflare Worker fits.
- Each request must carry a secret key so nobody else can control the game.

## Option C: the real app on an Arduino UNO Q
The UNO Q 4GB is an official Arduino board (about EUR 83) with a quad-core ARM processor, a 3D graphics chip and Debian Linux.

- **Cordial**, an open-source project, runs Roblox's Android app on Linux and supports ARM64. Its authors say it is untested on real ARM64 hardware, so nobody has proved this works.
- **Speed:** the processor is weaker than the weakest phones Roblox lists for its browser version. Expect it to be slow, if it starts (*estimate*).
- **Account risk:** Roblox may close accounts that use modified clients. It says people with edit permission will not be punished for using one inside their own place. Cordial itself says not to use an account you care about.
- **Cleaner route to watch:** Roblox now has an official browser version (Web Play, public beta since 1 December 2026). It supports Chrome on Windows, macOS and Android; other systems are blocked by default. If Roblox opens it to Linux on ARM, the UNO Q could run it without any unofficial software. Do not try to get around the block.

**Rule: never use Arda's or Tesvi's main Roblox accounts for option C.** Ask Roblox before trying it at all.

The UNO Q could later sit next to the GIGA and send it pictures over USB, using option D's code. Then everything in the chain is an Arduino. It would need a new case and a check of the power supply.

## Option D: streaming
- The GIGA's chip decodes JPEG pictures in hardware: about 10 ms measured by one developer for 640x480, plus 12 ms for colour conversion.
- Wi-Fi is the weak point. Users report slow speeds on Arduino's closely related Portenta H7. Prefer USB for video and measure before promising a frame rate.

## Decisions to make now
These are cheap today and expensive to change later.

1. **The core is C++, all apps are Luau.** Launcher, home screen, Pong, Feed Okan, music and the Roblox app's own menus are Luau. The core and the 3D engine are C++. Rule: C++ does anything that touches many pixels or runs thousands of times per frame, Luau decides what happens. Decided by Arda on 29 December 2026; it replaces the earlier plan of writing apps in C++. In the test on the real board the script took 0.7 ms per frame and the 3D up to 18.6 ms.
2. **Every app follows one interface:** start, update, draw, input, stop. The launcher treats the Roblox app like any other. Apps free everything they used when they stop, so the Roblox app can have the memory to itself. App commands borrow Roblox's style where it fits (`:Connect`, `task.wait`). Roblox games get Roblox's own names and behaviour, in a separate Luau space that cannot touch Aordos.
3. **Three layers, kept apart:** hardware layer (screen, touch, keys, sound, storage, network), core (app switching, memory, 2D drawing, input, sound, files, running Luau, the 3D engine), apps. Only the hardware layer may include Arduino headers.
4. **No PC simulator.** Dropped by Arda on 29 December 2026. Aordos is built and tested directly on the GIGA, which can send screenshots and take taps and apps over USB.
5. **3D is drawn at 400x240 and doubled to 800x480.** Text and menus are drawn at full size on top.
6. **A game world is a list of objects plus updates.** Local scripts (A), the live relay (B) and later features all feed the same list. Video (D) is a separate full-screen mode.
7. **Input is events:** key down, key up, touch. The keyboard already reports both. Touchscreen and keyboard are the only inputs; there is no mouse, at least not at first. Games that expect a mouse need touch or key controls when we port them.
8. **The GIGA does its own work.** It compiles scripts itself, measured on the real board. Decided by Arda on 29 December 2026; it replaces the earlier plan where a PC tool did this. It also reads binary `.rbxl` place files itself, since 1 January 2027. Only the old text format still has to be converted with `tools/roblox-levels` on the PC.
9. **Fixed memory budget,** checked in every build:

| Use | Where | Size |
|---|---|---|
| 3D picture, 400x240 | second fast bank (M4 core unused) | 188 KB |
| Depth buffer for games, or two strips for the home screen | main fast RAM, reserved for good | 192 KB |
| Depth and lists for the home screen | tight memory (DTCM), used by nothing else | 126 KB |
| Two full-screen pictures, 800x480 | SDRAM | 1.5 MB |
| Luau, for the open app and a Roblox game | SDRAM | 2 MB, enforced per app |
| Aordos' own stack | SDRAM | 0.5 MB, taken from "spare" |
| Compiling a script, only while an app opens | SDRAM | 1 MB stack, plus up to 3 MB. Must be done before the world objects are loaded |
| World objects, meshes, sounds | SDRAM | 3 MB |
| Network, files, spare | SDRAM | 1.5 MB |

## Aordos stands on its own
Goal set by Arda on 29 December 2026: a real operating system on a real computer, needing a PC or other outside help as little as possible. The ways to get there below are proposals.

| Job | On Aordos itself | State |
|---|---|---|
| Write and change apps | The app Code, and Claude | Works since 2 January 2027: write, run, jump to the line of a mistake. Claude is not tested with a real key yet. A console is missing |
| Manage files | A file manager for the built-in chip and the SD card | Files on the chip work since 1 January 2027, and the app Files shows, opens and deletes them since 2 January 2027. The SD card is missing |
| Get apps and games | Copy them to the SD card, later download them over Wi-Fi | Not tested |
| Set up the device | The app Settings: Wi-Fi, clock from the internet, brightness | Works since 2 January 2027. Sound is missing |
| Start without an SD card | Home, System and the settings in the program; all other apps, games and levels in our 7 MB of the GIGA's built-in 16 MB chip | Works since 1 January 2027, also when the chip is empty or damaged |
| Update Aordos | From a file or over Wi-Fi, with Arduino's `Arduino_Portenta_OTA` library, which lists the GIGA as supported | Not tested |
| Open Roblox place files | Read `.rbxl` on the GIGA | Works since 1 January 2027 for binary files, old and new. Missing: the old text format |
| Handle errors | An error screen with the script's line number | Error messages are tested on the board |

**What will still need a PC:** building the C++ core, installing Aordos the first time, and rescuing a board whose update failed.

Aordos runs on Mbed OS, the small kernel inside Arduino's board package, which provides threads and drivers. Say so when presenting it as an operating system.

## Stages
Each stage ends with something that can be shown.

1. **Board alive.** Screen, touch and one key working on the real GIGA. Choose the board package, and check that fast internal RAM of the size above is really available. *Done when a moving picture runs without flicker.* **Partly done 29 December 2026:** the moving picture runs smoothly and the fast memory is available. Touch works too. A key is still to test.
2. **Real speed test.** Upload `prototypes/giga-engine-test`. *Done when we have true frame rates. This decides how far option A can go.* **Done 29 December 2026:** 25.5 fps with up to 1000 parts, limited by the copy to the screen, not by the engine.
3. **Aordos core.** The core in C++, then launcher, Pong and Feed Okan in Luau. **Mostly done 29 December 2026:** core, launcher, Pong and a System app run on the GIGA, and 150 rounds of opening and closing lost no memory. Feed Okan is missing. *Done when you can open, close and switch between both apps on the GIGA without a restart or lost memory.*
4. **3D engine.** The Roblox app: Roblox's API, parts, camera, character movement, box collisions, sound. *Done when a small obstacle course written in Luau is playable on Aordos.* **Nearly done 29 December 2026:** Sky Steps runs at 50.9 pictures a second, and a script finished it in 33 seconds. Sound is missing, and Arda has not played it yet.
5. **First games.** A classic Roblox level first (Sword Fight in the Dark, then Crossroads; MIT licensed), then one simple Tesvi game, converted on Aordos if that works by then. *This is the first public claim: a Roblox game running natively on an Arduino.*
6. **Live link.** Option B in a test place. *Second claim: an Arduino playing in a live Roblox server.*
7. **UNO Q experiment.** Only after asking Roblox. *Third claim: the real app on an Arduino.*

## What to say publicly
- Say exactly what runs: "our Roblox game, running natively on an Arduino with our own engine". Calling A or B "the Roblox app on Arduino" would be wrong and easy to disprove.
- Do not name the engine after Roblox or use its logo or avatars. "Runs Luau games" is safe wording to start from; ask Roblox before a big launch.
- Port only games Tesvi owns, or Roblox's MIT-licensed classic levels. Check the licence of anything taken from the Creator Store before using it outside Roblox.
- On 29 December 2026 a short search found nobody who had done this. That is not proof. Search again before claiming "first".

See `docs/open-source-and-budget.md` for what Roblox has published, measured sizes and the space rules.

## Sources
- Browser version: https://devforum.roblox.com/t/web-play-public-beta-now-rolling-out/5011667
- 2 GB limit: https://endgametools.com/en/roblox/news/roblox-web-play
- Modified clients: https://devforum.roblox.com/t/an-update-on-automated-action-against-modified-clients/3640609
- HttpService limits: https://create.roblox.com/docs/cloud-services/http-service
- WebSockets in Studio only: https://devforum.roblox.com/t/websockets-support-in-studio-is-now-available/4021932
- Luau: https://github.com/luau-lang/luau
- Place files: https://github.com/rojo-rbx/rbx-dom
- Cordial: https://github.com/luohoa97/cordial
- UNO Q 4GB: https://store.arduino.cc/products/uno-q-4gb
- Quake on Arduino Nano Matter: https://www.cnx-software.com/2024/10/07/arduino-nano-matter-powered-gamepad-runs-quake-at-27-fps/
- JPEG decoding time: https://community.st.com/stm32-mcus-products-25/stm32h743-jpeg-decoder-performance-137474
- Slow Wi-Fi reports: https://forum.arduino.cc/t/portenta-h7-wifi-library-very-slow/1290850
