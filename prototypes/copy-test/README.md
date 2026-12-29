# Copy test
Which way of bringing a 400x240 picture to the 800x480 screen is fastest? Measured on the real GIGA with the screen running, 29 December 2026.

| Way | Total | Processor busy |
|---|---|---|
| Picture stored row by row, turned while copying (engine test) | 15.7 ms | 15.7 ms |
| Picture in the screen's order, processor writes each line twice | 7.1 ms | 7.1 ms |
| Same, one doubled line copied twice | 6.1 ms | 6.1 ms |
| **Same, graphics unit (DMA2D) copies strips of 16 lines** | **5.5 ms** | **1.2 ms** |
| Filling the whole screen with one colour, processor | 5.5 ms | 5.5 ms |
| Filling the whole screen, graphics unit | 5.4 ms | 0 ms |

"The screen's order" means: one line in memory is one column of the picture, from bottom to top, because the panel stands upright.
