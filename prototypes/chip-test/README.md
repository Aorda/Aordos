# What is on the built-in 16 MB chip, and how fast is it?
Run on the real GIGA on 1 January 2027. The test only reads; it never writes or erases.

| Section | Place | Size | Meant for | Found |
|---|---|---|---|---|
| 1 | 0 to 1 MB | 1 MB | Wi-Fi's own files | in use |
| 2 | 1 to 6 MB | 5 MB | updates over Wi-Fi | only the start holds something, 64 KB at most |
| 3 | 6 to 7 MB | 1 MB | Arduino's cloud settings | the same |
| 4 | 7 to 14 MB | 7 MB | the user's files | the same |
| none | 15.5 to 16 MB | 0.5 MB | a second copy of Wi-Fi's files | in use |

"Meant for" comes from Arduino's `QSPIFormat` example. What the starts of sections 2 to 4 hold was not looked at; an empty file system would look like this. Check before erasing.

**Reading, with the screen running:** 1 MB in 130 ms (8 MB a second), 64 KB in 8.1 ms, 16 KB in 2.0 ms, 4 KB in 0.52 ms, 256 bytes in 0.04 ms. The processor waits meanwhile. Writing was not measured.
