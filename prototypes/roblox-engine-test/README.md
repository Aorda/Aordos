# Roblox-style engine test
Shows that Luau and a small 3D engine fit a GIGA-class chip. Test code, not the start of the real engine.

- `scene.luau.h` holds the script. It uses the same calls as Roblox Studio (`Instance.new("Part")`, `CFrame.Angles`, `RunService.Heartbeat`).
- `demo.cpp` is the test engine: a few Roblox-like objects and a software 3D renderer at 400x240.
- `hello.cpp` checks that Luau compiles and runs a script on the chip.
- `start.c` and `m7.ld` start the emulated board. They are not for the real GIGA.
- `build.sh` downloads Luau, builds everything and runs it. Needs Linux or WSL.

Results are in `docs/roblox-plan.md`. The emulator counts instructions and does not model memory speed, so repeat this on the real board.

This is the first version, with the Luau compiler on the chip. The leaner one for the real board is in `prototypes/giga-engine-test`.
