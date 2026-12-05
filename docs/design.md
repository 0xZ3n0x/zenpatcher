# Design decisions

Choices made, and why. Open work is in [TODO](todo.md).

| Decision | Why |
|---|---|
| Everything that decides something is in `src/core`, with no console header; `src/ps5` only connects it to the console | `src/core` builds on a PC and is tested there with fakes; the console code stays thin, because only the console checks it |
| The console boundary is two structs of `std::function`: `GameAccess` (find the running game; stop it and hand over its memory) and `Memory` (read, write) | It is the only part a test replaces. `main` fills it in with the functions of `ps5/running_game` and `ps5/game_memory`, the tests with lambdas over a byte array; no interface, no inheritance, no virtual functions |
| Composition, no inheritance: `main` builds each part once and hands it to the ones that use it, by reference, through the constructor | What a class depends on is in its constructor; there are no global instances and no accessor functions |
| C++17 without exceptions and RTTI; the thin wrappers around console calls (`ps5/system/`) in C | A small payload with nothing from the runtime it does not need; the console calls are C APIs |
| Game launches come from kqueue process events on the app launcher, which is only watched, never written to | No polling, and a game is seen from its first executable; the `/mnt/sandbox` folder is only the fallback ([The program](program.md#following-game-launches-ps5kqueue_watcher-servicelaunch_tracker)) |
| Only game processes are patched, after the system reports the game | Nothing is injected into system processes; the cost is that a patch for code that runs once at start-up can be too late ([TODO](todo.md)) |
| The patch folder, `config.ini` and `enabled.txt` are not watched: they are looked at whenever they are needed | A file copied in or edited over FTP counts at once, without a restart and without a watcher thread |
| A patch file is parsed once and kept until it changes (inode, size, time) | The web page asks every 3 seconds and every game start needs the entries; parsing hundreds of files each time is not needed. The cost is the parsed entries in memory |
| A patch is named by a hash of its `Title`, `Name`, `AppVer` and `AppElf`, and every patch starts off | Moving or renaming a file keeps the choice; nothing is written into a game unless the user turned it on ([Patch file format](patch-format.md#turning-patches-on-dataghostpatcherenabledtxt)) |
| Every write is read back | A write can report success on a range that is not mapped; the read-back is the only proof |
| Lines that cannot be written yet are tried again with growing waits, about a minute in all; a game already open at start gets one attempt | A game that is still loading gets time; a pattern that has been overwritten is never found, so a game patched by an earlier instance is not scanned ten times |
| The web interface is on a fixed port, 7744, without a password, and changes only by `POST` | The home screen entry's link always matches; a link on another page cannot change anything |
| The payload always writes its log to klog | It is short (per start, file or game), so the build tested on a console is the one that is published, and a user can send the log without another build |
| The release file is stripped, without `.comment`, and has the build machine's folders overwritten | The SDK's prebuilt libraries name the folder they were built in; nothing of the machine that built a release should be in it |
