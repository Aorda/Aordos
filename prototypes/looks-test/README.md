# What would textures, lamps, see-through parts and meshes cost?
A test on the real GIGA, 1 January 2027. It is not part of Aordos. It draws one small courtyard at 400x240 in several ways, with the memory layout of Aordos's engine, while the screen keeps running. `result.png` shows four of the pictures, read back from the board: flat, textures, textures + 4 lamps, and everything with glass and a mesh.

| Picture | Time to draw |
|---|---|
| Flat colours, as Aordos does now | 2.9 ms |
| Textures | 9.4 ms |
| Flat colours + 4 lamps | 9.0 ms |
| Flat colours + three pieces of glass | 3.5 ms |
| Textures + 4 lamps + glass | 15.5 ms |
| The same + a mesh of 2,048 triangles (990 seen) | 18.9 ms |
| The same + a mesh of 8,192 triangles (3,982 seen) | 27.7 ms |
| Textures + 4 lamps + one pane before the whole picture | 23.2 ms |
| Close to a wall, flat / textures / textures + 4 lamps | 4.2 / 15.5 / 25.4 ms |

Add 5.7 ms for the copy to the screen. At 25.5 pictures a second there are 39 ms for everything, at 50.9 there are 19.6.

- **Textures** are 64x64 with smaller copies for far away, 11 KB each. Keeping them in fast memory made no difference.
- **Lamps** are worked out every 16 pixels and blended in between. They have no shadows, so they shine through walls.
- **See-through parts** cost about 0.08 ms for 1,000 pixels. They are drawn last; sorting several behind each other is not tested.
- **Meshes** cost about 3 ms for 1,000 triangles that are seen.
- Not tried yet: textures only on near parts, lamps worked out on every second line, skipping stretches that are hidden. All three should save time.

**Where the pictures and meshes come from:** a place file mostly holds links to Roblox's website, not the files. The 30 classic levels have 1,053 links to meshes and 1,047 to pictures. See-through parts, materials and lamps are in the file itself: 24 of the 30 levels have see-through parts, 7 use materials, 1 has lamps.

Build and upload it like the other prototypes. Over USB, `results` prints the table and `shot 0` to `shot 4` sends a picture.
