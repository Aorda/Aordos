#!/bin/bash
# Packs the test scripts into compiler_test/scripts.h, which is not in git. Usage: LUAU=/path/to/luau ./pack-scripts.sh
set -e; cd "$(dirname "$0")"
pack(){ printf 'static const unsigned char %s[] = {' "$1"; od -An -v -tu1 "$2" | sed 's/  */,/g; s/^,//; s/$/,/'; echo '};'; }
{ pack SCENE ../giga-engine-test/scene.luau; pack CHESS "$LUAU/bench/tests/chess.lua"; pack REGEX "$LUAU/bench/tests/vibemark67/regex.lua"; pack SQL "$LUAU/bench/tests/vibemark67/sql.lua"; cat ../giga-engine-test/giga_engine_test/scene_bytecode.h; } > compiler_test/scripts.h
