# Roblox level reader
- `rbxl.py` reads binary place files, `export.py` also reads the older XML ones. Needs Python and `pip install lz4`.
- `python3 export.py <level.rbxl> level.h <angle> <height> <distance>` writes the parts and a camera position to `level.h`. Example: `0.8 0.75 1.25`.
- `draw-level.cpp` draws `level.h` once, using the start-up files in `prototypes/roblox-engine-test`.
- `BrickColor.yaml` is the colour table from Roblox's creator-docs (CC BY 4.0, (c) Roblox Corporation).

Levels: https://github.com/Roblox/Old-Open-Source-Levels (MIT). This is a first test, not the finished converter.
