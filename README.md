<p align="center">
  <img src="assets/icon0.png" alt="ghostpatcher" width="160">
</p>

<h1 align="center">ghostpatcher</h1>

<h3 align="center">Game patches for PS5, applied when a game starts</h3>

<p align="center">
  Turn patches on from a web page; ghostpatcher writes them into the game for you.
</p>

---

ghostpatcher is a payload for jailbroken PS5 consoles. It runs in the background,
notices when a game starts, and writes the patches you turned on into the game's
memory: 60 FPS unlocks, no motion blur, another resolution and the like. Patches are
the community's **PS-Game-Patch** XML files; you choose which ones to use from a web
page, on the console itself or from a phone or PC on the same network.

## Features

- Applies patches to PS4 (`CUSA`) and PS5 (`PPSA`) games when they start, after a delay you set
- Tries again for about a minute while a game is still loading
- Web page with the installed games, their icons and versions, and a switch per patch,
  also while the game is not running
- Shows for the running game which patches apply and why the others do not (off,
  another version, another executable)
- Reads the PS-Game-Patch XML format, including pattern scans (`mask`, `mask_jump32`)
- Add, change or remove patch files over FTP; no restart needed
- A "ghostpatcher" entry on the home screen that opens the web page
- Patches games only, never system processes

## Why ghostpatcher

ghostpatcher was started before [ps-patch-system](https://github.com/illusionyy/ps-patch-system)
came along and is kept going on purpose, with one goal: interfere with the console as little
as possible. It writes nothing into system processes and puts no code of its own into a game;
it writes only the bytes a patch file asks for, and reads every one back. Some ideas come from
ps-patch-system, such as every patch starting off until you turn it on, and reading a game's
execute-only code with the console's debugger call.

| Topic | ps-patch-system | ghostpatcher |
|---|---|---|
| **Approach** | Hooks SceShellCore and holds each new game until it is patched | Watches game launches with kqueue and never writes to the system |
| **When it writes** | Before the game starts, so early patches work | After the game starts, so early patches can come too late |
| **System processes** | Modified; byte patterns per firmware | Untouched; no firmware dependency |
| **Scope** | Games, libraries (PRX), system patches, 120 Hz | The game's main executable only |
| **Code in the game** | Hooks and shellcode run inside it | None; only the patch file's bytes |
| **Writing** | `mdbg_copyin`, then kernel writes to physical memory | ptrace, every write read back, retried for about a minute |
| **Structure** | Several payloads talking over TCP and signals | One payload, tested on a PC |
| **Trade-off** | Earlier and wider, but more invasive | Minimal and safer, but no early or library patches |

The comparison comes from reading ps-patch-system's code, not from running the two side by side.

## What you need

- A PS5 that runs payloads, with [kstuff-lite](https://github.com/EchoStretch/kstuff-lite)
  running (for example with an ELF loader listening on port 9021)
- Patch files for your games, in the PS-Game-Patch XML format

## Install

1. Get `ghostpatcher.elf` (see [Build](#build)).
2. Send it to the console:

   ```sh
   nc --send-only <console-ip> 9021 < ghostpatcher.elf
   ```

   ghostpatcher starts, shows a notification with the address of its web page, and adds
   a **ghostpatcher** entry to the home screen. Sending the file again replaces the
   running copy.

## Use

1. Copy `.xml` patch files into `/data/ghostpatcher/patches/` on the console, with your
   usual FTP payload.
2. Open the web page: the **ghostpatcher** entry on the home screen, or
   `http://<console-ip>:7744/` from another device.
3. Pick a game and turn on the patches you want. Every patch starts off.
4. Start the game. After the delay (5 seconds by default) the patches are written and a
   notification says how many were applied. **Apply patches now** on the page writes
   them again into the running game.

A patch turned on while its game runs takes effect the next time the patches are
applied; one already written stays until the game restarts.

The settings are on the page and in `/data/ghostpatcher/config.ini`:

```ini
patches_auto=1    # 1 = apply patches when a game starts, 0 = off
patch_delay=5000  # ms to wait after the game starts before patching (0..600000)
```

The patches you turned on are listed in `/data/ghostpatcher/enabled.txt`, which you can
also edit by hand. How patch files are read and what each line type does is in
[`docs/patch-format.md`](docs/patch-format.md).

## Good to know

- The web page has no password: anyone on your network can open it. Use it on a network
  you trust.
- ghostpatcher patches a game a few seconds after it starts, once the system reports it.
  A patch for something that happens only at the very start of a game can come too late.
- A game that is already running when ghostpatcher starts is patched once; if it was
  patched by an earlier copy, a pattern that has been overwritten is not found again.
- Games on an extra drive, disc games and rest mode while ghostpatcher runs have not
  been tried yet.

## Troubleshooting

- **A patch is not applied:** the page shows for the running game why (`off`,
  `other version`, `other executable`). A file that is not well-formed XML is ignored
  as a whole.
- **Logs:** ghostpatcher writes a short log to the console's kernel log. With
  [klogsrv](https://github.com/ps5-payload-dev/klogsrv) running on the console:

  ```sh
  nc <console-ip> 3232 | grep '\[GHOSTPATCHER\]'
  ```

  It names the files read, each game found, and every patch applied or skipped, with
  the reason; a file with an XML error is logged with the line and column.

## Contributing

Reports from consoles and games that have not been tried are the most useful thing you
can send: open an issue or a pull request with what happened and the log.

The tests run on a PC and the code is formatted with `clang-format`; GitHub Actions
runs both, and the console build, on every pull request. Please add a test
for new behaviour (the fakes in `test/support/` stand in for the console) and keep
`third_party/` untouched. Open work is listed in [`docs/todo.md`](docs/todo.md).
Please do not send changes that patch or inject code into system processes.

## Build

Requirements: the [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) `v0.50` (expected
in `/opt/ps5-payload-sdk`), CMake 3.25 or newer, Ninja and Python 3. The tests also need
`clang++`.

```sh
git clone --recurse-submodules <this repository>
cd <repository>
cmake --workflow --preset ps5            # build/ps5/ghostpatcher.elf
cmake --workflow --preset ps5-release    # build/ps5/release/ghostpatcher.elf, the file to publish
cmake --workflow --preset asan           # the tests, on a PC
PS5_HOST=192.168.1.20 cmake --workflow --preset deploy   # build and send it to the console
```

An SDK in another folder, the release file, the tests and the CMake layout are
described in [`docs/build.md`](docs/build.md).

## For developers

How ghostpatcher works and how the code is organised is in [`docs/`](docs/README.md).

| Folder | What is in it |
|---|---|
| `src/` | the program: `core` (patches, games, the service; no console code), `ps5` (the console), `main.cpp` |
| `test/` | the tests for `src/core`, with fakes for the console |
| `docs/` | how the program works, the patch file format, the build |
| `web/` | the web page |
| `assets/` | the icon |
| `tools/` | build helpers |
| `cmake/` | CMake modules |
| `third_party/` | yxml, jsmn and GoogleTest (git submodules) |

## Legal notes

(General information, not legal advice.)

- ghostpatcher is not affiliated with or endorsed by Sony Interactive Entertainment.
  PlayStation and PS5 are trademarks of Sony Interactive Entertainment Inc.
- ghostpatcher contains no exploit and no copy protection circumvention. It needs a
  console on which you already run payloads.
- This repository contains no Sony code, binaries or decrypted system libraries, and no
  game patches.
- Running homebrew may go against Sony's terms for your console, and what the law says
  about it differs from country to country. Use is at your own risk.

## License

Copyright (C) 2026 0xZ3n0x

ghostpatcher is free software: you can redistribute it and/or modify it under the terms
of the GNU General Public License as published by the Free Software Foundation, either
version 3 of the License, or (at your option) any later version. See [LICENSE](LICENSE).
It is distributed in the hope that it will be useful, but without any warranty.

It is under the GPL because of the [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk)
that builds it: every payload built with it contains the SDK's start-up code (`crt1.o`:
`_start`, the loader, the `kernel_*`, `klog_*` and `mdbg_*` functions), and its headers are
GPL-3.0-or-later. ghostpatcher includes `ps5/kernel.h`, `ps5/klog.h` and `ps5/mdbg.h` and
calls those functions. The SDK's own `LICENSE` is the plain GPL-3.0 with no linking exception
(checked in December 2026), so a payload built with it has to be offered under the GPL
together with its source. The patch engine is based on
[elf-arsenal](https://git.etawen.dev/soniciso/elf-arsenal), whose own code is GPLv3+ too.

The third-party parts keep their own licenses, which work with the GPL:

- `third_party/yxml` and `third_party/jsmn` are MIT
- `third_party/googletest` is BSD-3-Clause and is only used for the tests
- the FreeBSD headers the SDK ships are BSD licensed

**Source of a release.** The `ghostpatcher.elf` of a release is GPL-3.0-or-later. Its source
is the version tag of the release in this repository (the release workflow builds the
file from that tag): `git clone --recurse-submodules` and
check out the tag. The source archive that GitHub offers for a tag holds ghostpatcher's own
files but not the submodules, so use the clone to get yxml and jsmn (and GoogleTest, which
is not in the file) at the exact commits the tag names. Anyone who has the file can ask for
that source here.

## Credits

- [kstuff-lite](https://github.com/EchoStretch/kstuff-lite) — kernel exploit and payload loader
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) — SDK for building PS5 payloads (GPLv3+)
- [elf-arsenal](https://git.etawen.dev/soniciso/elf-arsenal) — the patch engine ghostpatcher's is based on (GPLv3+)
- [PS-Game-Patch](https://github.com/illusionyy/PS-Game-Patch) — patch XML format
- [ps-patch-system](https://github.com/illusionyy/ps-patch-system) — the patcher some of ghostpatcher's ideas come from (Apache-2.0)
- [yxml](https://code.blicky.net/yorhel/yxml) — XML parser (MIT, `third_party/yxml`)
- [jsmn](https://github.com/zserge/jsmn) — JSON tokenizer (MIT, `third_party/jsmn`)
- [GoogleTest](https://github.com/google/googletest) — the tests (BSD-3-Clause, `third_party/googletest`)
- [klogsrv](https://github.com/ps5-payload-dev/klogsrv) — kernel log server
