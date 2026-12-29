#!/bin/bash
# Rebuilds src/cortex-m7/libluau.a from Roblox's official source. Linux or WSL.
# Usage: ARM=/path/to/arm-none-eabi-gcc-7/bin ./build-luau.sh   (use the compiler that comes with Arduino's GIGA package)
# The library sits directly in src/cortex-m7: with board package 4.6.0, Arduino CLI 1.6.1 does not look in an fpv5-d16-softfp subfolder.
set -e; cd "$(dirname "$0")"; ARM=${ARM:+$ARM/}; W=$(mktemp -d)
git init -q $W/luau; git -C $W/luau fetch -q --depth 1 https://github.com/luau-lang/luau.git 658989e5a686c2983fc47bbf28c20a4733aef232; git -C $W/luau checkout -q FETCH_HEAD
# Smaller memory pages: Luau's idle memory drops from about 258 KB to 66 KB.
sed -i 's/^const size_t kSmallPageSize = 16 \* 1024/const size_t kSmallPageSize = 2 * 1024/; s/^const size_t kLargePageSize = 32 \* 1024/const size_t kLargePageSize = 4 * 1024/' $W/luau/VM/src/lmem.cpp
grep -q "kSmallPageSize = 2 \* 1024" $W/luau/VM/src/lmem.cpp
F="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=softfp -ffunction-sections -fdata-sections -DNDEBUG -fno-math-errno -w -std=gnu++17 -fno-rtti -fno-exceptions -funsigned-char -DLUA_USE_LONGJMP=1 --specs=nano.specs -I$W/luau/Common/include -I$W/luau/VM/include"
for f in $W/luau/VM/src/*.cpp $W/luau/Common/src/*.cpp; do b=$(basename $f .cpp); O=-Os; [ $b = lvmexecute ] && O=-O2; ${ARM}arm-none-eabi-g++ $F $O -c $f -o $W/$b.o; done
rm -f src/cortex-m7/libluau.a; ${ARM}arm-none-eabi-ar rcsD src/cortex-m7/libluau.a $W/*.o; ${ARM}arm-none-eabi-strip -g src/cortex-m7/libluau.a; cp $W/luau/VM/include/*.h src/; rm -rf $W; ls -la src/cortex-m7/
