# Patch file format

How ghostpatcher reads a patch file, how a patch is turned on, and what each
line type writes. To install and use ghostpatcher, see the
[README](../README.md); the code is `src/core/patches/`.

## The file

Compatible with the [PS-Game-Patch](https://github.com/illusionyy/PS-Game-Patch) XML format.
Place `.xml` patch files in `/data/ghostpatcher/patches/`:

```xml
<?xml version="1.0" encoding="utf-8"?>
<Patch>
    <TitleID>
        <ID>CUSA00001</ID>
    </TitleID>
    <Metadata Title="Example Game"
              Name="Example Patch"
              AppVer="01.00">
        <PatchList>
            <Line Type="bytes" Address="0x01000000" Value="9090"/>
        </PatchList>
    </Metadata>
</Patch>
```

- **`<TitleID>`** — which game(s) the patch targets.
- **Turning patches on** — every patch starts **off** and is applied only
  once you turn it on (see below). A file's own `Enabled` / `isEnabled`
  attributes are not used, as in ps-patch-system.
- **`Title`**, **`Name`** — the game's and the patch's name; shown on the web
  page and part of the patch's key (below).
- **`Note`**, **`Author`** — shown under the patch's name on the web page (a
  `\n` in a note starts a new line).
- **`AppVer`** — if it doesn't match the game version, the patch is skipped.
  It may list several versions (`AppVer="01.00, 01.02"`); versions are
  compared as numbers, so `1.0` matches `01.00`. `AppVer="mask"` applies on
  every version (meant for pattern-scan patches). The game version is the
  higher of `APP_VER` (installed update) and `VERSION` (base game) among the
  parameters the game was launched with; native PS5 games carry
  `CONTENT_VERSION` instead of `APP_VER`. If none can be read, the version is
  unknown and a patch is applied without the version check (the log says so).
- **`AppElf`** — the executable the patch is for (e.g. `eboot.bin`). If the
  game is running a different executable, the patch is skipped; if omitted,
  the patch applies whatever the game runs. Compared without case.
- **Addresses** (`Address` and `ImageBase`) are hexadecimal, with or without
  `0x`. They are virtual addresses as if the executable were loaded at
  `ImageBase` (on `<Metadata>`); they are moved to where the game is really
  mapped. Without `ImageBase` the base is `0x400000`, the default load
  address of PS4 and PS5 executables. A line whose `Address` is not such a
  number is skipped, and so are all fixed-address lines of an entry whose
  `ImageBase` is not one.

The folder is not watched: whenever the patches are needed, files that are new
or have changed since the last look (by inode, size and time) are read again,
so adding or removing a file needs no restart.

## Turning patches on (`/data/ghostpatcher/enabled.txt`)

The patches you turned on are listed in `enabled.txt`, one per line: a key of
16 hex digits and, after `#`, the patch it stands for:

```
# Patches turned on, one per line (written by the web interface)
9f3c2a7b1d0e4f58  # Bloodborne / Skip Intro (01.09)
```

The web page writes it; it can also be edited over FTP, and is read again
every time patches are applied. The key is a hash (64-bit FNV-1a) of the
entry's `Title`, `Name`, `AppVer` and `AppElf`, so moving or renaming the
file keeps the choice, but a patch whose name or `AppVer` list changes starts
off again. Turning a patch on takes effect the next time the patches are
applied (**Apply patches now** or a new game start); one that was already
written stays until the game restarts.

Several files may name the same title. Entries that match in `Title`, `Name`,
`AppVer`, `AppElf`, `ImageBase` and every line are copies of one patch: it is
listed once, under the first file (`<title ID>.xml`, then the others by name),
and applied once. Entries with the same key but different lines are listed
each, and are turned on and off together.

## Line types

| `Type` | `Value` | Written as |
|---|---|---|
| `byte`, `bytes16`, `bytes32`, `bytes64` | integer: hex with a `0x`, `#` or `$` prefix, otherwise decimal; `-` allowed | 1 / 2 / 4 / 8 bytes, little-endian |
| `bytes` | hex string (`0x` prefix and spaces optional) | the bytes as given |
| `float32`, `float64` | decimal number (`1.0`) | IEEE float / double |
| `utf8` | text | UTF-8 bytes |
| `utf16` | text | UTF-16LE |
| `mask` | hex string | written where the pattern is found |
| `mask_jump32` | hex string (code for the cave) | see below |

A patch file must be well-formed XML. A file that is not (e.g. a bare `&`
instead of `&amp;`, or a missing closing tag) is ignored as a whole, and the
log names the line and column of the error. Comments are skipped, so a
`<Line>` inside `<!-- -->` is not applied.

Text values accept XML entities (`&amp;`, `&#x41;`) and the escapes `\n`
`\t` `\r` `\0` `\\` `\xNN`. Strings are not terminated automatically; add
`\0` when the game expects a terminator.

A value that does not parse (e.g. `256` for `byte`) skips that line and is
logged; the rest of the patch is still applied.

## Pattern-scan types

For `mask` and `mask_jump32` the `Address` attribute holds a byte pattern
instead of an address, e.g. `"48 8B ?? 05 ? C3"` (`?` or `??` matches any
byte). The pattern is searched for in the main executable the game is running
(usually `eboot.bin`); the first match is used. The game's memory is read with
the console's debugger call (`mdbg_copyout`), because the code of PS5 games is
mapped execute-only; ptrace is the fallback. Patches are written with ptrace.
A pattern that is not found is logged with the number of bytes that could not
be read.

- **`Offset`** (optional, default `0`) — added to the match address to get the
  address to patch; may carry a sign (`+6`, `-0x4`).
- **`mask`** writes `Value` at that address.
- **`mask_jump32`** builds a detour through a code cave:
  - **`Target`** — a byte pattern that finds the start of the cave (unused
    space such as a run of `CC` padding).
  - **`Size`** (optional, default `5`, minimum `5`) — how many bytes at the
    patch address are replaced: a 5-byte `jmp rel32` into the cave followed by
    `nop` padding.
  - `Value` is copied into the cave, followed by a `jmp` back to the patch
    address + `Size`.

```xml
<Metadata Title="Example Game" Name="Pattern example" AppVer="mask">
    <PatchList>
        <Line Type="mask" Address="48 8B ?? 05 C3" Offset="3" Value="90 90"/>
        <Line Type="mask_jump32" Address="F3 0F 11 ?? ?? 48" Size="6"
              Target="CC CC CC CC CC CC CC CC CC CC CC CC CC CC CC CC"
              Value="F3 0F 59 05 00 00 00 00"/>
    </PatchList>
</Metadata>
```
