# Worlds larger than the memory
**This is a plan. Nothing of it is built yet** (2 January 2027). Levels with up to about 13,000 parts fit into the memory as they are, see `engine.md`. This is for everything above that: Aordos installs the level once into a file that it can read in blocks, and while playing it loads what is near.

What exists already: `place/source.h` reads a place file piece by piece without building a world, and `core/files` reads and writes large files in pieces.

## Which parts stream
A part streams if all of this is true; everything else is always there ("resident"):
- class `Part`, `WedgePart` or `CornerWedgePart`, anchored, without children, without attributes or a speed
- no property in the file refers to it (`PrimaryPart`, `Part0`, `ObjectValue`, ...)
- nothing that is not anchored lies within half a stud of it. So loose things always keep what they stand on

If the resident part of a world is too large, for example because nothing in it is anchored, installing refuses it with that reason.

## Installing
```cpp
namespace place {
typedef void (*Progress)(float done);           // 0 to 1, also keeps the watchdog quiet
const char *install(Source &from, const char *to, Progress tell);   // nullptr when it worked
}
```
It runs without an open game. The original `.rbxl` stays on the chip and is still used for everything resident. Beside it comes `mine/worlds/NAME.aow`.

1. Read `INST`, `PROP`, `PRNT` once. Parts of the three classes become `struct Rough { V3 p; const Look *look; const Turn *turn; uint16_t name; uint8_t cls, flags; int32_t parent; }`, 28 bytes. Looks are refined with the class table, the same way as in `BasePart::wear`.
2. `flags` collects the reasons against streaming: has children, referred to, not anchored, has something else.
3. Mark the cells of 4 studs that the boxes of parts that are not anchored touch, in a table of 64 KB (a hash of the cell). An anchored part whose box touches a marked cell is resident. So is one that covers more than 4,096 cells.
4. Sort into tiers by radius: below 3.5, 7, 14, and above. Split each tier at the middle of its longest side until at most 128 parts are left.
5. Write blocks, then tables, then the end (`files::create` only writes forwards).

Memory: 2.8 MB for 100,000 parts, 0.4 MB for finding parents, and the largest piece of the file twice. Refuse pieces above 2 MB and more than 100,000 streaming parts, with a clear message. Time: about 25 s (est.), nearly all of it erasing and writing 1.6 to 2 MB on the chip.

## The file `.aow`
Numbers are little-endian. Every table starts at a multiple of 4.

| Part | Content |
|---|---|
| Head, 16 bytes | `"AOW1"`, `u32 version`, `u32 size` and `u32 sum` of the original file |
| Blocks | `u32 sum` (CRC-32 of the rest of the block), `u16 count`, `u16 runs`; `count` times `struct Grain { V3 p; uint16_t kind, turn; }` (16 bytes); `runs` times `{ u16 parent, u16 count }`. At most about 2 KB |
| Kinds | The first 108 bytes of `Look`, `u8 class`, `u8 0`, `u16 name` |
| Turns | 9 floats |
| Names | `u16 length`, text |
| Parents | `i32` number in the original file |
| Streamed | One bit for each number in the original file: this object is in a block |
| Index | `struct Block { float box[6]; uint32_t at; uint16_t count; uint8_t tier, spare; }`, 32 bytes |
| End, 64 bytes | Place and count of each table, `u32 sum` of all tables, `"AOW1"` |

`version` is a checksum over names, types and offsets of all `SHARED` members. After a change to `Look`, or if the original file changed, the world is installed again.

## Playing: `place/stream.h`, new
```cpp
class Stream {
public:
  static Stream *open(World &w, const char *name, const char *&why);   // reads the tables, 100 to 200 KB
  ~Stream();
  bool skips(int32_t number) const;             // the loader leaves this object out
  void parentIs(int32_t number, Object &o);     // the loader tells which objects the parents are
  void step(V3 feet);                           // once per picture
  void now(V3 feet);                            // everything within 64 studs at once: start and respawn
  bool ready(const float *box) const;           // are all blocks here that touch this box?
};
```
| Rule | First value |
|---|---|
| A block is wanted within | 200, 400, 800, 1,600 studs for the four tiers |
| It is forgotten at | 1.15 times that |
| New blocks per picture | 1 read (2 KB, about 0.3 ms) |
| New parts per picture | 32, or 1 ms |
| Forgotten parts per picture | 64 |
| Searching the index | a quarter of it per picture; nearest first, in relation to the distance of its tier |

- **A part arrives:** `world.create(class)`, take the look, turn and name of its kind (only counters), `setParent(parent)`. Its parent's link gives nothing any more: leave it out. Events fire as for any new part.
- **No memory:** stop loading until something was forgotten. Never stop the game for it.
- **A damaged block:** one message, and the block stays empty.
- **Walking faster than it loads:** `Humanoid::before` sets `walker.frozen` while the 8 studs below the feet are not `ready`. Loose pieces that are not `ready` skip their step: no gravity, no movement. `Physics` asks through a function pointer, because it must not know streams.

## Forgetting, and what was changed
Each loaded block remembers the links of its parts (4 bytes each). When the block goes, for each part:
- the link finds nothing, or the part is `destroyed`, has another parent, is `kept`, `watched`, `jointed` or `tied`, has children, or has more than one owner: **leave it alone** and set its "taken" bit
- else: remove it without events

A part whose bit is set is not created again. The bits cost 12.5 KB for 100,000 parts. `kept` is set by `Object::set`, `setParent`, `setAttribute`, `Scripts::listen` and `World::link`, but not while `Stream` itself creates a part.

So what a script changed stays changed, what was destroyed stays destroyed, and no list of changes has to be kept up to date elsewhere.

## Known limits of the first version
- A model that is moved or cloned while some of its parts are far away loses touch with them: they stay where they were, and the copy does not have them.
- Parts with a mesh or decal are resident.
- Rays and explosions do not reach parts that are not loaded.

## Order of work
**1. Installing**, and a test world of 100,000 parts, made from one number and saved as `.rbxl`, in groups of at most 8,192.
- *Test:* a PC program reads the `.aow` and the rest and compares all parts with the original. Cut the file at every block; damage it 800 times.

**2. Streaming.**
- *Test:* a world of 8,000 parts once whole and once streamed with very large distances gives the same pictures. Walk away and back: changed parts stay changed, destroyed ones stay gone. Cross the large world at 16 and 100 studs/s on the GIGA.
- *Done when* no picture takes longer than two others, and the memory stays below 4 MB.
