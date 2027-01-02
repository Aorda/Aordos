#!/bin/bash
# Rebuilds src/cortex-m7/libluaucompiler.a from Roblox's official source. Git Bash, WSL or Linux.
# Usage: ARM=/path/to/arm-none-eabi-gcc-7/bin [LUAU=/path/to/luau] ./build-compiler.sh   (use the compiler that comes with Arduino's GIGA package)
# Without LUAU it downloads the same version as libraries/Luau. The two must always match.
set -e; cd "$(dirname "$0")"; OUT=$PWD; ARM=${ARM:+$ARM/}; W=$(mktemp -d)
if [ -z "$LUAU" ]; then LUAU=$W/luau; git init -q "$LUAU"; git -C "$LUAU" fetch -q --depth 1 https://github.com/luau-lang/luau.git 658989e5a686c2983fc47bbf28c20a4733aef232; git -C "$LUAU" checkout -q FETCH_HEAD; fi
cd "$LUAU"; mkdir -p "$W/o"
export O="$W/o" GXX="${ARM}arm-none-eabi-g++" F="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=softfp -Os -ffunction-sections -fdata-sections -DNDEBUG -fno-math-errno -w -Wno-psabi -std=gnu++17 -fno-rtti -fexceptions -funsigned-char --specs=nano.specs -ICommon/include -IVM/include -IVM/src -ICompiler/include -ICompiler/src -IAst/include -IBytecode/include -IBytecode/src -IInliner/include"
# BytecodeGraph.cpp is an optional optimiser that does not build with this compiler version.
ls Ast/src/*.cpp Bytecode/src/*.cpp Compiler/src/*.cpp | grep -v BytecodeGraph.cpp | xargs -P8 -I{} bash -c '"$GXX" $F -c {} -o "$O/$(basename {} .cpp).o"'
A="$OUT/src/cortex-m7/libluaucompiler.a"; rm -f "$A"; "${ARM}arm-none-eabi-ar" rcsD "$A" "$O"/*.o; "${ARM}arm-none-eabi-strip" -g "$A"
"${ARM}arm-none-eabi-objcopy" --redefine-sym malloc=luau_compiler_malloc "$A"   # the finished bytecode: the program decides where it goes
cp Compiler/include/luacode.h "$OUT/src/"; cp LICENSE.txt "$OUT/"; rm -rf "$W"; ls -la "$OUT/src/cortex-m7"
