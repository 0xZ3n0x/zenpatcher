# ghostpatcher architecture

Developer documentation: how the program is built and how it works. To
install and use ghostpatcher, see the [README](../README.md).

A PS5 payload that runs in the background, follows game launches, and writes
the patches the user turned on into the game's memory. A web page on port 7744
lists the installed games and turns their patches on and off.

The program is C++17 without exceptions and RTTI; the thin wrappers around
console calls are C11. Naming: classes `PascalCase`, functions and methods
`camelCase`, members `m_camelCase`, file-level state `s_camelCase`, constants
`kPascalCase`, namespace `patcher`. Dependency rule:
`ps5 -> service -> titles -> patches -> util`; nothing outside `src/ps5`
includes it or a console header. Why it is built this way is in
[Design decisions](design.md).

| Path | Role |
|---|---|
| `src/main.cpp` | entry point and the whole start-up, in order ([The program](program.md#start-up-srcmaincpp)) |
| `src/core/` | everything that builds on the PC too, without console headers; the library `ghostpatcher_core` that the payload and the tests link |
| `src/core/util/` | `File` (fd RAII) and `writeFile`, `LOG`, `jsonString`, `trim` and `splitLines`, the paths under `/data/ghostpatcher` |
| `src/core/patches/` | the file format and its parser (`patch_file`), the title ID → file index (`patch_index`), what names a patch (`patch_key`: keys, copies, labels), the patches the user turned on (`enabled_list`, `enabled.txt`), whether an entry fits a game (`matching`: versions, AppVer, `entryStatus`) |
| `src/core/titles/` | the installed games (`installed_titles`) and the system's `param.sfo` / `param.json` (`app_params`) |
| `src/core/service/` | the console boundary (`game_access`: `RunningGame`, `Memory`, `GameAccess`), writing and checking patch lines in one game (`PatchWriter`), patching the running game for the watcher and the web interface (`PatchService`), following game launches (`LaunchTracker`), generic HTTP (`http`), the web interface's routes and answers (`WebApi`), `config.ini` (`ConfigFile`), the home screen entry's `param.json` (`shortcut_param`) |
| `src/ps5/` | the only code that needs the console: finding the running game and its version (`running_game`), stopping a game and reading and writing its memory through ptrace and mdbg (`game_memory`), the kqueue event loop around a `LaunchTracker` (`KqueueWatcher`), the socket server around a `WebApi` (`http_server`), the home screen entry (`shortcut`) |
| `src/ps5/system/` | thin C wrappers around console calls: ptrace, notifications, privilege escalation, the app installer; and the process list (`process.hpp`, a C++ template) |
| `test/` | GoogleTest: `test/core/` mirrors `src/core/`, the stand-ins for the console are in `test/support/fakes.hpp` |
| `web/index.html`, `assets/icon0.png` | the web page and the home screen icon, embedded at build time (`tools/embed.py`) |
| `tools/` | `embed.py` (a file as a C array), `scrub_paths.py` (the release file) |
| `cmake/`, `CMakePresets.json` | the build ([Build and tests](build.md)) |
| `third_party/` | yxml, jsmn and GoogleTest, git submodules pinned to a commit and never edited ([third_party/README.md](../third_party/README.md)) |

## Where to read

| File | What is in it |
|---|---|
| [The program](program.md) | Start-up, following game launches, patching a game, threads, the web interface, installed games, the home screen entry, settings and logging. |
| [Patch file format](patch-format.md) | The XML format, `enabled.txt`, line types and pattern scans. |
| [Build and tests](build.md) | Presets and workflows, the CMake layout, the tests, the release file and deploying. |
| [Design decisions](design.md) | Choices made, and why. |
| [TODO](todo.md) | Open work and what has not been tried on a console. |
