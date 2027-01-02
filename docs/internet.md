# Internet, Claude and the PC
Added on 2 January 2027. What apps can use is in `docs/apps.md`; this is how it works inside.

## The way to a server
| Part | Job |
|---|---|
| `src/hw/net` | Wi-Fi, and one encrypted connection at a time, in a task of its own. Uses Mbed's network directly, because Arduino's Wi-Fi library blocks the whole program while it connects |
| `src/core/web` | HTTP/1.1, the queue of requests, the library `web`, and what is remembered: the network and the key |
| `lib/roots.pem` | the 8 certificate authorities that Aordos trusts |
| `aordos.ps1 online` | the other way, through the USB cable: the PC opens the connection and passes the bytes on. They are encrypted on the GIGA, so the PC cannot read them. Good for tests, and where there is no 2.4 GHz Wi-Fi |

- Tested on the board: real requests to Anthropic, Roblox and Open-Meteo. Servers with an expired certificate, a self-made one or the name of another server were refused before anything was sent.
- Expiry dates are not checked (Mbed is built without that). The expired server was refused for another reason.
- With Wi-Fi about 82 KB of fast memory stay free, and a connection takes 1 to 2 seconds. Joining is done 7 to 10 seconds after the start.
- Not tested: what Settings says to a wrong password, and other routers than Arda's.
- **The radio's driver is ready-made (`libmbed.a`) and needed three cures**, all found on 2 January 2027. Before them, 1 of 20 starts reached the network when apps were opened in the first seconds; afterwards 44 of 44 did.
  1. Arduino puts the network's buffers into the third block of the D2 memory (`lwip_ram_heap`, 0x30044000) without switching that block on. `hw::begin` does it now.
  2. When a transfer to the radio hangs, the driver leaves the interface as it is, and every later transfer fails. `__wrap_cyhal_sdio_bulk_transfer` in `net.cpp` resets it and tries again. `do net` counts such cases.
  3. Joining can take half a minute inside the driver. So the tasks `net` (the radio) and `talk` (the connection) are separate.
- Do not switch the radio off and on again (`WHD_EMAC::power_down` and `power_up`): the driver crashes when it starts twice.
- Take the events away from the line (`sigio(nullptr)`) before deleting the `TLSSocketWrapper` above it. Otherwise the end of a connection crashes the GIGA. Through the cable it worked, so test both ways.
- A router that was not told about a restart refuses the GIGA for up to half a minute. So `restart` and uploads say goodbye first, and joining is tried several times.
- The Wi-Fi password and the key lie unencrypted in the GIGA's program memory. No app and no USB command gives them out, but somebody who has the GIGA and knows how can read them. So use a key of its own with a spending limit.

## Secrets
Arda enters them, nobody else. They never belong in a file, a commit, a log or a chat.
```powershell
powershell -ExecutionPolicy Bypass -File tools\wifi.ps1
powershell -ExecutionPolicy Bypass -File tools\claude-key.ps1
```
Both ask with hidden input and send the answer only over the cable. The Wi-Fi can also be set on Aordos, in Settings.

## Which app may do what
`apps::trusted` is true for apps that came with Aordos or were pushed from the PC, not for those in `mine`. Only trusted apps see the network's name, all files and the messages from the PC. Only the app `claude` can have a request signed with the key, and only to `api.anthropic.com`: Aordos adds the key itself, the app never sees it. Only the app `shortcuts` can press keys on the PC. `tests/mine/trial-stranger.luau` tries 19 of these doors.

## Claude (`apps/claude.luau`)
- Claude Opus 5.6 through the Messages API, as a stream. Anthropic keeps the conversations of this model for 30 days; the app says so in its settings.
- Claude's thinking is only valid in the conversation it belongs to. So what was sent once is never changed: every message is kept as finished JSON, and the instructions and tools are stored with the conversation. New instructions only reach new conversations.
- Tools: notes, timers, opening apps, reading the guides (`docs/apps.md` and `docs/engine-api.md`, which `sync` puts on the chip), reading and writing apps, and searching the web. Claude asks before it reads notes or replaces anything, and has no tool for deleting. An app is only saved if it compiles.
- If Anthropic's safety check declines a question, another model may answer (`fallbacks`). If none does, the question is taken out of the conversation.
- The costs are worked out from what the server reports and stop at a limit per month, at first $20. They are an estimate; the real bill is at platform.claude.com.
- **Not tested yet: a real key.** `tests/pc/pretend.py` plays the server and checks every request the way the real one does: turns, tools, thinking and search results. Use it after every change:
```powershell
py -3 firmware\aordos\tests\pc\pretend.py
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 do "online; claude pretend on; open claude; wait 900; tap 300 445; wait 400; type hello; key enter down; wait 2500; shot a.png"
```
Words in the question choose the answer: `note`, `read my notes`, `timer`, `two things`, `app`, `look up`, `open`, `long`, `refuse`, `break`, `busy`, `wrong key`, `broken json`, `missing`.

## Messages from the PC
`aordos.ps1 notify "Build done"` shows a message above every app and lights up the screen. Desk keeps the last ten. Any program on the PC can call it, for example when a long job is finished.

## A keyboard for the PC (`src/hw/keys`, app Shortcuts)
The GIGA starts once more and then is also a USB keyboard, until its next restart. The normal connection stays on the same COM port, and uploads work in this mode too. Tested on Windows 11 with F13 to F16, alone and with Ctrl, Shift and Alt. Use only such keys in tests: they arrive in whatever window is open.
Letters follow the American layout, so on a German keyboard `y` and `z` are swapped.

## USB commands for all this
`net`, `net scan`, `net forget`, `net try` (joins without remembering), `where TASK` (the places on a task's stack, for finding out where it hangs; `where` lists the tasks), `peek ADDRESS COUNT` (reads registers), `online` (inside `do`), `notify TEXT`, `type TEXT` (up to 60 letters, only while an app wants text), `claude pretend on|off`.
