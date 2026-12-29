#!/bin/bash
# Builds Luau (Roblox's open-source language) for a Cortex-M7 and runs the tests in QEMU.
# BytecodeGraph.cpp (an optional optimiser) is skipped: it does not compile on this 32-bit toolchain and is not needed.
# Needs: git, python3, gcc-arm-none-eabi with newlib and libstdc++, qemu-system-arm. On Windows use WSL.
set -e; cd "$(dirname "$0")"; mkdir -p build
[ -d luau ] || { git init -q luau && git -C luau fetch -q --depth 1 https://github.com/luau-lang/luau.git 658989e8 2>/dev/null && git -C luau checkout -q FETCH_HEAD || { rm -rf luau; git clone -q --depth 1 https://github.com/luau-lang/luau.git; }; }
CPU="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard"
G=$(dirname "$(find luau -name BytecodeGraphParser.h | head -1)")
INC="-Iluau/Common/include -Iluau/VM/include -Iluau/VM/src -Iluau/Compiler/include -Iluau/Compiler/src -Iluau/Ast/include -Iluau/Bytecode/include -Iluau/Inliner/include -I$G"
for d in Common VM Bytecode Ast Compiler; do for f in luau/$d/src/*.cpp; do [ "$(basename "$f")" = BytecodeGraph.cpp ] && continue; o=build/${d}_$(basename "$f" .cpp).o; [ -f "$o" ] || echo "$f $o"; done; done | xargs -r -P"$(nproc)" -n2 bash -c "arm-none-eabi-g++ $CPU -O2 -ffunction-sections -fdata-sections -DNDEBUG -fno-math-errno -w -Wno-psabi $INC -std=gnu++17 -fno-rtti -fexceptions -c \$0 -o \$1"
arm-none-eabi-ar rcs build/libluau.a build/*_*.o
arm-none-eabi-gcc $CPU -O2 -w -fno-builtin -c start.c -o build/start.o
run(){ # source, output name, defines
  arm-none-eabi-g++ $CPU -O2 $3 -std=gnu++17 -w -ffunction-sections -fdata-sections $INC $1 build/start.o -Lbuild -Wl,--start-group -lluau -lc -lm -lstdc++ -lgcc -Wl,--end-group -nostartfiles -Tm7.ld -Wl,--gc-sections -Wl,--no-warnings -o build/$2.elf
  arm-none-eabi-size build/$2.elf | tail -1
  qemu-system-arm -M mps2-an500 -nographic -icount shift=0 -semihosting-config enable=on,target=native -kernel build/$2.elf; }
run hello.cpp hello ""
for n in 100 300 1000; do run demo.cpp demo$n "-DCOUNT=$n"; done
echo "Frames saved as frame<count>.raw (400x240, RGB565, little-endian)"
