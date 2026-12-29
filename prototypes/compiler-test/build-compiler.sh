#!/bin/bash
# Builds Luau's compiler for the GIGA and packs a few test scripts. Runs in Git Bash, WSL or Linux.
# Usage: ARM=/path/to/arm-none-eabi-gcc-7/bin LUAU=/path/to/luau ./build-compiler.sh
# Without LUAU it downloads the same Luau version as libraries/Luau. Output goes to build/, which is not in git.
set -e; cd "$(dirname "$0")"; ARM=${ARM:+$ARM/}; OUT=$PWD/build/libraries/LuauCompiler; O=$PWD/build/o
mkdir -p "$OUT/src/cortex-m7" "$O"
if [ -z "$LUAU" ]; then LUAU=$PWD/build/luau; [ -d "$LUAU" ] || { git init -q "$LUAU"; git -C "$LUAU" fetch -q --depth 1 https://github.com/luau-lang/luau.git 658989e5a686c2983fc47bbf28c20a4733aef232; git -C "$LUAU" checkout -q FETCH_HEAD; }; fi
HERE=$PWD; cd "$LUAU"
export O GXX="${ARM}arm-none-eabi-g++" F="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=softfp -Os -ffunction-sections -fdata-sections -DNDEBUG -fno-math-errno -w -Wno-psabi -std=gnu++17 -fno-rtti -fexceptions -funsigned-char --specs=nano.specs -ICommon/include -IVM/include -IVM/src -ICompiler/include -ICompiler/src -IAst/include -IBytecode/include -IBytecode/src -IInliner/include"
# BytecodeGraph.cpp is an optional optimiser that does not build with this compiler version.
ls Ast/src/*.cpp Bytecode/src/*.cpp Compiler/src/*.cpp | grep -v BytecodeGraph.cpp | xargs -P8 -I{} bash -c '"$GXX" $F -c {} -o "$O/$(basename {} .cpp).o"'
rm -f "$OUT/src/cortex-m7/libluaucompiler.a"; "${ARM}arm-none-eabi-ar" rcsD "$OUT/src/cortex-m7/libluaucompiler.a" "$O"/*.o
cp Compiler/include/luacode.h "$HERE/../giga-engine-test/giga_engine_test/scene_bytecode.h" "$OUT/src/"
printf '#pragma once\n#include "luacode.h"\n' > "$OUT/src/LuauCompiler.h"
pack(){ printf 'static const unsigned char %s[] = {' "$1"; od -An -v -tu1 "$2" | sed 's/  */,/g; s/^,//; s/$/,/'; echo '};'; }
{ pack SCENE "$HERE/../giga-engine-test/scene.luau"; pack CHESS bench/tests/chess.lua; pack REGEX bench/tests/vibemark67/regex.lua; pack SQL bench/tests/vibemark67/sql.lua; } > "$OUT/src/scripts.h"
cat > "$OUT/library.properties" <<P
name=LuauCompiler
version=0.1.0
author=Roblox Corporation (Luau); packaged for Aordos
maintainer=Aordos
sentence=Luau compiler, test build for the Arduino GIGA.
paragraph=Only for prototypes/compiler-test.
category=Other
url=https://github.com/luau-lang/luau
architectures=mbed_giga,mbed
precompiled=true
ldflags=-lluaucompiler
P
ls -la "$OUT/src/cortex-m7"
