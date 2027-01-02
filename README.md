# Aordos

A handheld computer with its own OS, running on an Arduino. It also runs classic Roblox levels.

| | |
|---|---|
| ![Home screen](docs/pictures/home.png) | ![Crossroads](docs/pictures/crossroads.png) |
| ![Feed Okan](docs/pictures/feed-okan.png) | ![Worlds](docs/pictures/worlds.png) |
| ![Pong](docs/pictures/pong.png) | ![Brick Battle](docs/pictures/brick-battle.png) |
| ![Code](docs/pictures/code.png) | ![Desk](docs/pictures/desk.png) |

These pictures come straight from the device.

I made Aordos 1.0 in high school: a tiny black and white screen with Pong and a game where you feed my friend Okan. This is 2.0.

## What it does

- **The home screen is a small planet.** Every app is a building on it.
- **It compiles its own apps.** They're written in Luau, and you can write, run and fix them on the device.
- **It has everyday apps:** notes, files, a desk clock with weather and a focus timer, settings, and a page of shortcut buttons that types on your PC.
- **It goes online by itself**, over Wi-Fi with encrypted connections.
- **It has its own 3D engine**, with parts, physics, characters and Roblox-style scripts.
- **It opens real Roblox place files.** 16 classic levels are included. Crossroads has 1,766 parts and runs at about 25 frames per second. The largest, Pirates Heaven, has almost 13,000. The scripts are the originals, except for five weapons that weren't in the files, so I wrote new ones.

The core and the engine are C++. Apps and games are Luau.

## What's missing

- There's an app for talking to Claude that can also write new apps. So far I've only tested it against a made-up server.
- Screen and touch work. The keyboard, battery, speaker and memory card aren't connected yet.
- There's no sound, and no textures or meshes. Modern Roblox games won't look or play right.
- Levels with up to about 13,000 parts fit. Larger worlds don't yet.

## Try it

You need an [Arduino GIGA R1 WiFi](https://docs.arduino.cc/hardware/giga-r1-wifi/), a [GIGA Display Shield](https://docs.arduino.cc/hardware/giga-display-shield/), a USB-C cable and a Windows PC with [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/).

Install the board package and the touch library:

```powershell
arduino-cli core update-index
arduino-cli core install arduino:mbed_giga@4.6.0 --run-post-install
arduino-cli lib install Arduino_GigaDisplayTouch@1.1.2
```

Connect the GIGA's USB-C port, then build and upload from the folder of this repository. The first build takes a few minutes.

```powershell
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 run
```

On a new board, prepare the built-in chip once and send the apps and games to it:

```powershell
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 do "files setup"
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 sync
```

This uses the chip from 7 to 14 MB. If something is already stored there, `files setup` stops and changes nothing.

## Where things are

| | |
|---|---|
| [`docs/apps.md`](docs/apps.md) | Write your own app |
| [`docs/internet.md`](docs/internet.md) | Wi-Fi, Claude and the connection to the PC |
| [`docs/engine-api.md`](docs/engine-api.md) | Make a 3D game, and what's different from Roblox |
| [`docs/engine.md`](docs/engine.md) | How the engine works |
| [`docs/roblox-plan.md`](docs/roblox-plan.md) | The plan, with measured speeds |
| [`firmware/aordos`](firmware/aordos) | The OS, apps and games |
| [`case`](case) | The 3D-printed case. Not tested with the real parts yet |
| [`prototypes`](prototypes) | Small tests from along the way |
| [`CLAUDE.md`](CLAUDE.md) | Parts, wiring and notes for working on it with Claude |

## Licence

My work is under the [MIT licence](LICENSE). The photos of Okan are not: please don't reuse them. What others made is listed in [THIRD-PARTY.md](THIRD-PARTY.md).

Aordos isn't connected to Roblox, Arduino or Anthropic.
