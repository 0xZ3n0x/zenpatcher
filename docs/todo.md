# TODO

Open work, and what has not been tried on a console.

- **Other executables** — some patches name an executable a game starts
  besides `eboot.bin`. This has been tried with Assassin's Creed: The Ezio
  Collection, whose menu (`eboot.bin`) and three games (`Scimitar*.elf`)
  replace each other as new processes: each was found and got its own patch.
  Not covered: a second process running beside the first one, and an `AppElf`
  that is loaded as a module rather than started, which is skipped.
- **Early patching** — ghostpatcher writes only after the system reports the
  running game and `patch_delay` has passed, so the game has already begun to
  run; a patch for code that runs once at start-up can be too late. The method
  of ps-patch-system catches a launch much earlier: it hooks SceShellCore,
  which then waits for the patcher's answer while the new process is patched
  (from reading its code; not compared on a console). ghostpatcher does not do
  this, as it does not patch system processes.
- **Not tried on a console** — rest mode while the payload runs, games on an
  extra drive and disc games.
