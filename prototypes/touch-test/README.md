# Touch test
Checks the Display Shield's touchscreen. Needs only the GIGA, the shield and a USB-C data cable.

**Result on the real board, 29 December 2026:** all five targets registered, at most 26 pixels off. Three fingers at once were recorded. The touches covered x 36-727 and y 36-407, so the outer edges, and four or five fingers, are not tested yet.

1. Install the library: `arduino-cli lib install Arduino_GigaDisplayTouch@1.1.2`
2. Build and upload `touch_test`.
3. Tap the five targets, one after the other. The screen then turns dark green: a coloured circle with a cross follows each finger, up to five.
4. The board repeats its results over USB every two seconds at 115200.

A red screen means the touch chip does not answer.
