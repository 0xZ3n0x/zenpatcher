# Build and tests

How the CMake build is laid out, how the tests run, and how a release file is
made. The short version is in the [README](../README.md#build).

## Presets and workflows

Everything is built with CMake presets (`CMakePresets.json`), each in
`build/<preset>`. A workflow preset configures, builds and, for the host, runs
the tests in one command (`cmake --workflow --preset <name>`):

| Workflow | What it does |
|---|---|
| `ps5` | the payload, `build/ps5/ghostpatcher.elf` |
| `ps5-release` | the file to publish, `build/ps5/release/ghostpatcher.elf` (below) |
| `deploy` | builds the payload and sends it to the console at `$PS5_HOST` (below) |
| `asan` | the host tests under AddressSanitizer and UndefinedBehaviorSanitizer |
| `debug`, `release` | the host tests, debug and release builds |

After the first run, `cmake --build --preset <name>` builds again and
`ctest --preset <name>` runs the tests.

The SDK's path is written once, as `PS5_PAYLOAD_SDK` (`/opt/ps5-payload-sdk`)
in the hidden preset `ps5-sdk`, and the toolchain file is taken from there.
For an SDK somewhere else, put a preset that inherits `ps5` and sets only that
path in a `CMakeUserPresets.json`, which is not committed:

```json
{
  "version": 6,
  "configurePresets": [
    { "name": "my-ps5", "inherits": "ps5", "environment": { "PS5_PAYLOAD_SDK": "/path/to/sdk" } }
  ],
  "buildPresets": [ { "name": "my-ps5", "configurePreset": "my-ps5" } ]
}
```

## CMake layout

| File | What it holds |
|---|---|
| `CMakeLists.txt` | the options and the folders only |
| `cmake/ps5_payload_flags.cmake` | flags for every target of the payload build, `third_party` included: `-Os`, LTO, `--gc-sections`, the console's target and sysroot (repeated so that `compile_commands.json` alone tells an editor how to read the code) |
| `cmake/host_sanitizers.cmake` | AddressSanitizer and UndefinedBehaviorSanitizer for every host target, GoogleTest included |
| `src/core/CMakeLists.txt` | `ghostpatcher_core`: every `.cpp` under `src/core`, built on both machines |
| `src/ps5/CMakeLists.txt` | `ghostpatcher_ps5`: the console code and the web page and icon as C arrays (`tools/embed.py`, into `build/<preset>/src/ps5/gen/`) |
| `src/CMakeLists.txt` | adds `core`; with the SDK's toolchain also `ps5`, links `main.cpp` into the payload `ghostpatcher`, and adds the `release` and `deploy` targets |
| `test/CMakeLists.txt` | the tests against `ghostpatcher_core` |
| `third_party/CMakeLists.txt` | yxml, jsmn and, for the tests, GoogleTest; checks that the submodules are there |

The options are `ENABLE_TEST` (the host tests, on by default) and
`ENABLE_SANITIZE`; both are forced off with the SDK's toolchain. A new source
file in a folder under `src/` is picked up without listing it. The build uses
`-Wall -Werror` on our code; `third_party` is built without `-Werror`.

## Tests

Everything that decides something runs without a console: the patch file
parser, the version rules, the patch engine (against a fake game memory), the
reaction to game starts and exits, and the patch service and web interface end
to end over a fake game. `src/ps5` only connects these to the console and has
no tests; the console build and the console itself are its only check.

The tests use GoogleTest. `test/core/` has one folder per folder of
`src/core/` and one `<module>_test.cpp` per module; the stand-ins for the
console are in `test/support/fakes.hpp`. Every `TEST` is its own ctest test:

```bash
cmake --workflow --preset asan
ctest --preset asan -R Pattern            # only the tests whose name matches
build/asan/test/ghostpatcher_tests --gtest_filter='PatchWriter.*'
```

Every build folder has a `compile_commands.json` (`build/ps5` for `src/`,
`build/asan` for `test/`) that an editor can read.

## Release file

A pushed version tag builds and publishes it (see GitHub Actions below). By
hand, from a clean checkout of the release tag:

```bash
rm -rf build && cmake --workflow --preset ps5-release
```

That is `build/ps5/release/ghostpatcher.elf` and its `ghostpatcher.elf.sha256`:
the payload without the compiler note, and with the folders of the machine
that built it taken out. The SDK's prebuilt libc++abi and libunwind name the
temporary folder they were built in; `tools/scrub_paths.py` overwrites such
folders with text of the same length and fails the build when one is left.
Publish only this file, not `build/ps5/ghostpatcher.elf`. The version is
`project(... VERSION ...)` in `CMakeLists.txt`, compiled in as `VERSION_TAG`.

## Deploy

```bash
PS5_HOST=192.168.1.20 cmake --workflow --preset deploy
```

That builds the payload and sends it with Ncat (`nc --send-only`) to an ELF
loader on the console. `PS5_HOST` is the console's IP address and must be
given; it is read when the `deploy` target runs and not stored in the build
folder. The port is the CMake cache variable `PS5_PORT`, `9021` by default.

## GitHub Actions

`.github/workflows/ci.yml` runs on every push to `main` and every pull request:
the host tests (`asan`, `debug`, `release`), a `clang-format` check with the
version the code is formatted with (21.1.8), and the release file built with
the SDK, uploaded as an artifact.

`.github/workflows/release.yml` runs when a `v*` tag is pushed. It checks that
the tag is on `main` and matches the version in `CMakeLists.txt`, builds the
release file and publishes it with its SHA-256 as a GitHub release.

Both use the SDK release `v0.50`, pinned in `SDK_VERSION`; build with the same
release locally, so that the file tried on a console is the one published.
