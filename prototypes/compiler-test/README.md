# Compiler test
Measures what it costs to compile Luau scripts on the GIGA itself instead of on the PC. Needs only the GIGA and a USB-C data cable.

**Result on the real board, 29 December 2026** (highest optimisation level, compiler memory in the slow 8 MB memory):

| Script | Lines | Size | Time | Memory while compiling | Stack |
|---|---|---|---|---|---|
| Our test scene | 40 | 1.6 KB | 7 ms | 56 KB | 6.6 KB |
| Chess engine | 865 | 20 KB | 66 ms | 415 KB | 7.7 KB |
| Regex library | 2,039 | 76 KB | 188 ms | 1.2 MB | 8.1 KB |
| SQL database | 3,337 | 110 KB | 218 ms | 1.4 MB | 9.5 KB |

- **Storage:** 258,104 bytes (252 KB): 769,524 bytes with the compiler, 511,420 without. Both contain the test scripts. Measured before the hard cases below were added; with them it is 771,348 and 515,692.
- **Permanent memory:** under 2 KB.
- The finished bytecode, up to 85 KB here, comes from ordinary fast memory and is not in the table.
- The test scene gives exactly the same bytecode as `luau-compile` on the PC.
- A compiled script runs, and a broken one gives a normal error with its line number.
- Not tested: whether the three larger scripts also match the PC's bytecode.

**Hard cases, all on the real board.** None crashed, all memory came back, and scripts still ran afterwards.

| Case | Result | Stack |
|---|---|---|
| Too many registers (400 tables inside each other) | normal error with line number | 188 KB |
| 100 brackets, tables or functions inside each other | compiled | 51-83 KB |
| 5000 inside each other | normal error, stopped at Luau's limit of 1000 | up to 811 KB |
| Only 300 KB of memory for the chess script | stopped, memory given back | 7.7 KB |

Normal scripts need under 10 KB of stack, but nesting can need far more, and a stack that is too small would crash the device. So give the compiler about 1 MB of slow memory as its stack while it runs, or lower `LuauRecursionLimit`.

The three larger scripts come from the benchmarks in Luau's own repository.

## Build
In Git Bash, from the Aordos folder. `ARM` is the compiler that comes with Arduino's GIGA package.
```
ARM="$LOCALAPPDATA/Arduino15/packages/arduino/tools/arm-none-eabi-gcc/7-2017q4/bin" prototypes/compiler-test/build-compiler.sh
arduino-cli compile --fqbn arduino:mbed_giga:giga --libraries libraries --libraries prototypes/compiler-test/build/libraries \
  --build-property "compiler.c.elf.extra_flags=-Wl,--wrap=_Znwj,--wrap=_Znaj,--wrap=_ZdlPv,--wrap=_ZdaPv,--wrap=_ZdlPvj,--wrap=_ZdaPvj" \
  prototypes/compiler-test/compiler_test
```
The `--wrap` part sends the compiler's memory requests to the slow memory. For the size without the compiler, add `--build-property "compiler.cpp.extra_flags=-DWITH_COMPILER=0"`.
