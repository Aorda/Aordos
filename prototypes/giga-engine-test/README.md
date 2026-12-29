# Engine speed test for the real GIGA
Runs `scene.luau` with 100, 300 and 1000 parts, draws it on the Display Shield and prints the real frame times. **It builds, and its parts were checked in an emulator, but it has not run on a physical board yet.**

1. Copy `libraries/Luau` into your Arduino libraries folder, or pass `--libraries <Aordos folder>/libraries` to arduino-cli.
2. Open `giga_engine_test`, choose the Arduino GIGA R1 (main core) and upload.
3. Open the Serial Monitor at 115200. Each line shows frames per second and where the time goes.
4. If the picture is upside down, set `FLIP` to 1.

No battery, wiring or soldering needed: GIGA, shield and a USB-C data cable.

To change the scene, edit `scene.luau`, then run `luau-compile --binary -O2 -g1 scene.luau` on the PC and put the bytes in `scene_bytecode.h`. Use a Luau release from December 2026 (commit 658989e); other versions may use a different bytecode format.
