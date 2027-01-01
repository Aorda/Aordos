# What is on the built-in 16 MB chip, and how fast is it?
Run on the real GIGA on 1 January 2027. The test only reads; it never writes or erases.

| Section | Place | Size | Meant for | Found |
|---|---|---|---|---|
| 1 | 0 to 1 MB | 1 MB | Wi-Fi's own files | `4343WA1.BIN` and `CACERT.PEM` |
| 2 | 1 to 6 MB | 5 MB | updates over Wi-Fi | an empty FAT file system |
| 3 | 6 to 7 MB | 1 MB | Arduino's cloud settings | something that is not FAT, 64 KB at most |
| 4 | 7 to 14 MB | 7 MB | the user's files | was an empty FAT file system. **Since 1 January 2027 Aordos keeps its files here**, see `firmware/aordos/src/core/files.h` |
| none | 15.5 to 16 MB | 0.5 MB | a second copy of Wi-Fi's files | in use |

"Meant for" comes from Arduino's `QSPIFormat` example.

**Reading, with the screen running:** 1 MB in 130 ms (8 MB a second), 64 KB in 8.1 ms, 16 KB in 2.0 ms, 4 KB in 0.52 ms, 256 bytes in 0.04 ms. The processor waits meanwhile.

## Writing and erasing
Measured in Aordos on 1 January 2027, only in our own section. The chip says `1F 89 01`: an AT25SF128A from Adesto (now Renesas), not a Macronix. Times as Aordos gets them, with the chip's own time in brackets.

| | With Arduino's library | Now, in `src/hw/giga.cpp` |
|---|---|---|
| Write 4 KB | 47.8 ms | 7.7 ms (a page of 256 bytes needs 0.41 ms) |
| Erase 4 KB that were used | 70 ms | 68 ms |
| Erase 4 KB that were empty | 2.7 ms | 0.5 ms (0.44 ms) |
| Save 1 MB on empty blocks | 13.4 s | 2.5 s |
| Save 1 MB on used blocks | 30.8 s | 20 s |

- **Why the library is slow:** it asks whether the chip is ready, but sleeps for a whole millisecond before each question, and it asks three times for every 256 bytes.
- **What is slow now is erasing used blocks**, and that is the chip itself. Larger pieces go faster: 64 KB at once took 240 ms, 32 KB took 135 ms. Aordos does not use that: LittleFS erases one block of 4 KB at a time, just before it writes. Erasing free places in advance, before a large level is installed, would bring 1 MB down to the 2.5 s above.
- **Reading could be 2.5 times as fast at the same 40 MHz:** 4 KB in 0.21 ms instead of 0.52. The library takes every byte from the processor's QSPI unit one by one, and that is the limit, so a higher speed alone changes nothing. Taking 4 bytes at a time helps, and was right in 20 of 20 tries of 64 KB, also at 48, 60 and 80 MHz (0.12 ms). Aordos does not use it yet. Through the file system 4 KB from anywhere take 0.89 ms, because they mostly lie in two blocks and LittleFS first has to find these.
