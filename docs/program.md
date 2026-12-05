# The program

How ghostpatcher starts, follows game launches, patches a game, and serves its
web interface and home screen entry. To install and use it, see the
[README](../README.md).

## Start-up (`src/main.cpp`)

Everything the payload does at start-up is in `main`, in this order; nothing
runs before it (no global constructors).

1. A crash shows a notification and writes a backtrace to the console log.
2. The process names itself `ghostpatcher.elf`, which a second copy and other
   payloads see in the process list.
3. It escalates itself to root, the system auth ID and every capability
   (`ps5/system/jailbreak.c`). Without those privileges it shows a
   notification and stops: no data folder, no ptrace, no app installer.
4. It ends an earlier instance of itself, if one is still running: two would
   patch every game twice and fight over the web port.
5. It starts the user service and prepares `/data/ghostpatcher/` (open to
   anyone, so patches can be copied in over FTP), writing a default
   `config.ini` when there is none.
6. It builds the service's objects once and hands each one to the ones that
   use it (see [Design decisions](design.md)), and reads the patch folder.
7. It installs the home screen entry, starts the web server on its own thread,
   and runs the watcher, which returns only when it cannot watch at all.

## Following game launches (`ps5/kqueue_watcher`, `service/launch_tracker`)

Games are found through kqueue process events — no polling. The system's app
launcher, `SceSysCore.elf`, is watched together with every process it forks
from then on; this only asks the kernel to report their forks, new executables
and exits, and writes nothing into any of them. When a process of a `CUSA` or
`PPSA` title starts an executable, the payload asks the system which game is
running (`sceSystemServiceGetAppIdOfRunningBigApp` and
`sceSystemServiceGetAppTitleId`) and takes the process with that app ID. The
system reports a game some time after the executable has started, so it looks
every 100 ms for up to 5 seconds. A game's exit is an event too.

Only if the launcher cannot be watched (it has not happened on the console
this was tried on), the payload watches the `/mnt/sandbox` folder instead and
looks for a game after each change there. That finds a launch later and may
miss a game that starts another executable. A notification appears only if
neither can be watched.

`KqueueWatcher` only turns events and timers into calls of `LaunchTracker`,
which decides what to do and is tested on the PC.

## Patching a game (`service/patch_service`, `service/patch_writer`)

When a game starts, its patches that are turned on are applied after a
configurable delay (`patch_delay`), and a notification shows how many were
applied. The delay is a kqueue timer, so a game that exits meanwhile is
noticed and no longer patched.

- The game is stopped with ptrace for each attempt; its memory is read with
  `mdbg_copyout` (the code of PS5 games is mapped execute-only), ptrace as the
  fallback, and written with ptrace. Every write is read back: a write can
  report success on a range that is not mapped.
- Lines that could not be written yet (a pattern not there yet, say, because
  the game is still loading) are tried again after 1.5 seconds, then after 3,
  6 and from then on every 8: 10 attempts in all, about a minute plus the time
  they take. Lines already written are not written again. After the last
  attempt a notification says that some patches could not be applied.
- A game that is already open when the payload starts is patched too, but
  with a single attempt: it may have been patched by an earlier instance, and
  a pattern that has been overwritten is not found again (such a patch is then
  reported as not applied).
- Only game processes are patched, never system processes.

Which entries apply to a game (version, executable, turned on) is decided by
`patches/matching`; the file format is in [Patch file format](patch-format.md).

## Threads

The watcher runs on the main thread, the web server on its own, with one
short-lived thread per connection: browsers keep spare connections open
without sending anything, which must not hold up the others. The watcher and
the web interface share one `PatchService`, which looks at or writes into a
game one call at a time; `PatchIndex`, `ConfigFile` and `EnabledList` have
their own locks.

## Web interface (`service/web_api`, `ps5/http_server`, `web/index.html`)

Once the payload runs, a notification shows the address:
`http://<console-ip>:7744/`. The page shows:

- the running game, its version and executable, and whether it was patched;
- the installed games with their icon, version and number of patches, also
  those without one; titles that only have a patch file are shown on request;
- for the chosen game every patch with a switch to turn it on or off — also
  while the game is not running, for patches that must be in place at
  start-up. For the running game it shows whether each applies (`applies`,
  `off`, `other version`, `other executable`), otherwise `on`, `off` or
  `other version` (than the installed one). Patches for other versions that
  are off are shown on request;
- the settings of `config.ini`, which it saves;
- **Apply patches now**, which patches the running game again at once.

The page asks for `/api/status` every 3 seconds.

| Endpoint | Purpose |
|---|---|
| `GET /` | the page (embedded from `web/index.html`) |
| `GET /api/status` | version, settings, number of patch files, running game (`null` when none) |
| `GET /api/titles` | the installed games, then the titles that only have a patch file: `id`, `name`, `version`, `installed`, `patches` (number of entries, for installed games) |
| `GET /api/icon?title=<ID>` | an installed title's icon (PNG) |
| `GET /api/patches?title=<ID>` | a title's patch entries (without `title`, the running game's): `titleId`, `version`, `running`, and per entry `key`, `file`, `name`, `note`, `author`, `appVer`, `appElf`, `lines` (their number), `enabled`, `status` (`applies`, `on`, `off`, `version`, `elf`) |
| `POST /api/enable?key=<16 hex digits>&on=0\|1&title=<ID>` | turn one of the title's patches on or off; answers with `/api/patches` |
| `POST /api/config?auto=0\|1&delay=<ms>` | save the settings (a value left out is kept); `delay` is 0..600000; answers with `/api/status` |
| `POST /api/apply` | apply the patches to the running game now: `applied` (entries), `complete`; `409` when no game runs |

Calls that change something are `POST` only, so a link cannot trigger them.
Every connection is closed after one response, and nothing is cached. The
page loads nothing from outside, because the console may be offline. The
console's own browser draws pages at 1920x1080 whatever the video output is,
so text looks soft on a 1440p screen; in that browser the page uses larger,
brighter text.

### Installed games (`titles/`)

A title is installed when `<dir>/<title ID>/app.pkg` exists in `/user/app`,
`/mnt/ext0/user/app` or `/mnt/ext1/user/app`; only `CUSA` and `PPSA` IDs are
looked at. Name, version and kind come from what the system keeps about it:

| | PS4 (`CUSA`) | PS5 (`PPSA`) |
|---|---|---|
| File | `/system_data/priv/appmeta/<ID>/param.sfo` | `/user/appmeta/<ID>/param.json` |
| Name | `TITLE` | `titleName` of the default language |
| Version | the higher of `APP_VER` and `VERSION` | `contentVersion` |
| A game (apps are left out) | `CATEGORY` `gd` or `gp` | `applicationCategoryType` `0` |

The icon is `/user/appmeta/<ID>/icon0.png`. These are not documented
interfaces. Games on an extra drive and disc games have not been tried.

## Home screen entry (`ps5/shortcut`, `service/shortcut_param`)

At start-up ghostpatcher installs a home screen entry, **ghostpatcher**, whose
only content is a link to `http://127.0.0.1:7744/` and an icon
(`assets/icon0.png`, embedded in the payload). Its files are in
`/user/app/GHPT00001/sce_sys/` and the system's app installer
(`libSceAppInstUtil`, loaded at run time and looked up by name, since with its
stub library in the link the payload does not start) registers it. A
`.registered` file in `/user/app/GHPT00001/` marks that as done; the entry is
installed again only when that file is missing or the payload brings another
`param.json` or icon. The entry only works while the payload runs.

## Settings (`service/config_file`)

`/data/ghostpatcher/config.ini`:

```ini
patches_auto=1    # 1 = automatic patching on, 0 = off
patch_delay=5000  # delay in ms after game launch before applying patches
```

`patch_delay` is held to 0..600000 ms, as on the web page. The file is not
watched; it is read whenever a setting is needed (when a game starts or a
patch is tried again, and when the web page asks), and parsed only when its
text has changed, so a bad line is logged once. A change made over FTP needs
no restart. Text after `#` is a comment. When the file does not exist at
start-up, ghostpatcher writes it with these defaults. Saving from the web
interface rewrites the file, so comments of your own are lost.

## Logging (`util/log.hpp`)

The payload always writes to klog, each line prefixed with
`[GHOSTPATCHER][<file>]`. It says little: start-up, the patch files read, and
for each game what was patched or skipped and why — nothing per web request or
per chunk of a scan. The console's address is shown on screen but not logged.
On the PC, where there is no klog, `LOG` compiles away. To follow the log,
see Troubleshooting in the [README](../README.md#troubleshooting).
