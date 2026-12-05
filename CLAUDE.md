# ghostpatcher: rules for Claude Code

`README.md` is for users: what ghostpatcher does, how to install and use it. `docs/` explains how the program is built and how it works; `docs/README.md` is the index and has the table of folders and modules. Read the part you are touching before changing it, and keep it true: when code changes, change the text that describes it in the same change.

Everything in the repo is in English: code, identifiers, comments, docs, log messages, commit messages and pull request text.

## Layout and layers

- Dependency rule: `ps5 -> service -> titles -> patches -> util`. Everything that needs the console, and every console header, lives in `src/ps5/`; `src/core/` (`util`, `patches`, `titles`, `service`) has none and builds on the host. No two files share a name, even in different folders.
- `src/main.cpp` holds all of the start-up, in order (`docs/program.md`). Nothing runs before `main` (no constructors).
- Include project headers by their path from `src/core/` (`#include "patches/patch_file.hpp"`), and the console code's headers by their path from `src/` (`#include "ps5/system/notify.h"`).
- C++17 everywhere but the C files in `src/ps5/system/` (C11, `.c` / `.h`, headers wrapped in `extern "C"`; no `stdbool.h`: functions return 0 or a negative value on failure). No exceptions, no RTTI. Naming: classes `PascalCase`, functions and methods `camelCase`, members `m_camelCase`, file-level state `s_camelCase`, constants `kPascalCase`, namespace `patcher`.
- Objects: the service's parts are classes (`PatchIndex`, `ConfigFile`, `EnabledList`, `PatchWriter`, `PatchService`, `LaunchTracker`, `WebApi`, `KqueueWatcher`). `main` builds each one once and hands it to the ones that use it by reference, through the constructor: no global instances and no accessor functions. Parsing and formatting stay plain functions; a class of nothing but static functions is a set of plain functions.
- Composition over inheritance: no inheritance and no virtual functions. The console boundary is two structs of `std::function`, `GameAccess` and `Memory`, filled in by `main` with the functions of `ps5/running_game` and `ps5/game_memory`, and by the tests with lambdas. Notifications are not part of it: the code in `src/ps5` calls `notify` itself.
- `third_party/` holds git submodules pinned to a commit and never edited (`third_party/README.md`).
- Format with `clang-format` (`.clang-format`: Microsoft style, pointers left, braces on every `if`, `else`, `for` and `while` body, even a single line, `template <...>` on its own line) on everything except `third_party`.
- Logging goes through `LOG` / `LOGE` from `log.hpp` with the `"GHOSTPATCHER"` tag and the file's name as subtag (`"patch_writer"`); the payload always writes to klog, and on the host (`LOGGING` not defined) it compiles away. Log what happens once per start, file or game, never per request or per chunk of a scan, and never the console's address.
- Tests: GoogleTest, `test/core/` mirrors `src/core/` with one `<module>_test.cpp` per module, `TEST(Module, What)` with `EXPECT_EQ` where two values are compared and `EXPECT_TRUE` otherwise. The fakes for the console are in `test/support/fakes.hpp`.

## Keep it simple

ghostpatcher is meant to stay a small daemon. Do not add layers.

- No interfaces or wrappers for a single caller; use a plain function or a concrete class. The only replaceable parts are `GameAccess` and `Memory`. A small helper with one caller is fine when it makes the code easier to read.
- Decisions go into `src/core` as plain functions or classes that are tested on the host; `ps5` only connects them to the console. Something replaceable is allowed only at that boundary, where the fakes in `test/support/fakes.hpp` are its second implementation.
- Prefer early returns. Do not add options nobody asked for, and do not add error handling for cases that cannot happen.
- Patch game processes only. Do not patch or inject code into system processes (SceShellCore, SceShellUI, ...).
- No personal data in code, comments, docs, logs or commit messages: no real names, e-mail addresses, home directory paths, user names, console serials or the addresses of someone's own network. Use made-up values in examples (`192.168.1.20`). Only the copyright line in the README's License section and the licence notices that come with the code in `third_party/` may name a person.
- ghostpatcher is GPL-3.0-or-later (`LICENSE`, and why in the README's License section): every file of ours starts with an `SPDX-License-Identifier: GPL-3.0-or-later` line, new files too. Code taken from elsewhere must have a GPL-compatible licence.
- Comments follow the surrounding code: short, plain English, explaining why or what the bytes mean, not narrating the code.

## Build

- CMake with presets; `docs/build.md` describes the layout. The root `CMakeLists.txt` holds only the options (`ENABLE_TEST`, `ENABLE_SANITIZE`) and the folders; each folder applies them to its own targets. In CMake files, no early `return()`: put conditional parts inside `if() ... endif()`.
- The build uses `-Wall -Werror`; it must stay warning-free in the `ps5` build and on the host.
- Console build: `cmake --workflow --preset ps5` (SDK path once, as `PS5_PAYLOAD_SDK` in the hidden preset `ps5-sdk`), output `build/ps5/ghostpatcher.elf`.
- Host tests: `cmake --workflow --preset asan` (clang, AddressSanitizer and UndefinedBehaviorSanitizer). Run them when `src/core` changes, and add a check for new parsing rules. Nothing else runs off the console: the `ps5` build is the only check for `src/ps5` and `main.cpp`, so keep them thin, and say so when a change there has not been run on the console.
- The workflow `ps5-release` builds the file to publish, `build/ps5/release/ghostpatcher.elf` with its SHA-256. Publish only that file.
- Only send the elf to the console (`PS5_HOST=<console-ip> cmake --workflow --preset deploy`) when asked.

## Git

- Commit messages are in English: an imperative subject line without a trailing period, then a short body saying what and why when it is not obvious.
- No `Co-Authored-By` line and no "Generated with Claude Code" line in commit messages or pull request descriptions. Claude's name does not appear in them.
- Do not push unless asked. Never force-push without saying so first; use `--force-with-lease`.
- GitHub flow: `main` is always releasable. Every change is made on a short-lived branch started from an up-to-date `main`, named after the work (`fix/restore-page-protection`, `feat/mask-patch-type`), and goes into `main` through a pull request. Do not commit to `main` directly unless the user asks for it.
- Pull requests go to `main`. Delete the branch once it is merged. A release is a version tag `v<version>` on `main` matching `project(... VERSION ...)` in `CMakeLists.txt` (compiled in as `VERSION_TAG`); pushing it runs `.github/workflows/release.yml`, which builds and publishes the release file. `.github/workflows/ci.yml` runs the host tests, the format check and the console build on every pull request; the SDK release both use is pinned in `SDK_VERSION`.
- Merging a pull request: squash is the usual choice. When a branch holds many changes that are worth telling apart in the history, keep its commits instead. Suggest one, the user decides.

## Reporting

- Say what was verified (console build, host tests, run on the console) and what was not. Do not claim a console behaviour that was not run.
