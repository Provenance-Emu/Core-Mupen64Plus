# Core-Mupen64Plus

Static [Mupen64Plus](https://github.com/mupen64plus/mupen64plus-core) core
library for Apple platforms, built for [Provenance](https://provenance-emu.com),
the multi-system emulator for iPhone, iPad and Apple TV
([App Store](https://apps.apple.com/us/app/provenance-app/id1596862805),
[source](https://github.com/Provenance-Emu/Provenance)). It emulates the
Nintendo 64: the R4300 CPU, the RCP's interfaces, cartridges, the 64DD,
controller paks and save states.

This repository builds only the emulator core library (`mupen64plus-core`).
The video, RSP, audio and input plugins, and Provenance's Swift and
Objective-C wrappers, live in the Provenance repository.

## Use

Add `https://github.com/Provenance-Emu/Core-Mupen64Plus.git` at an exact
version and depend on the `libmupen64plus` product. Headers keep the core's
`src/` tree under `mupen64plus/`: `#include <mupen64plus/api/m64p_frontend.h>`,
`<mupen64plus/main/main.h>`, `<mupen64plus/plugin/plugin.h>` and so on. The
`libmupen64plus` module covers the public `api/m64p_*.h` headers. Define
`M64P_CORE_PROTOTYPES` before including `m64p_frontend.h` to call
`CoreStartup` and `CoreDoCommand` directly.

The core is built with `IN_OPENEMU`, so the app supplies what a standalone
Mupen64Plus would take from its own front end and from SDL:

- `new_vi`, called on every vertical interrupt;
- the `event_*` hooks, `VidExt_InFullscreenMode`, `VidExt_VideoRunning`,
  `OverrideVideoFunctions`, `ScreenshotRomOpen` and `TakeScreenshot`;
- SDL threads, mutexes, condition variables and timers (`compat/SDL`).

`smoke/main.c` defines all of them. Link `z` and the CoreFoundation framework as well (`osal/files_macos.c` uses CFBundle).

| Platform | Minimum OS | Architectures |
| --- | --- | --- |
| iOS | 17 | arm64 device, arm64 and x86_64 simulator |
| tvOS | 17 | arm64 device, arm64 and x86_64 simulator |
| macOS | 14 | arm64 and x86_64 |
| Mac Catalyst | 17 | arm64 and x86_64 |
| visionOS | 1 | arm64 device and simulator |
| watchOS | 9 | arm64_32 device, arm64 and x86_64 simulator |

## Layout

- `mupen64plus-core/`: submodule, Provenance's fork
  ([mupen64plus-core](https://github.com/Provenance-Emu/mupen64plus-core),
  branch `Provenance-master`), pinned in `engine.json`.
- `engine.json`: source allowlist (the interpreters, no dynarec), compiler
  flags, exported headers. The header rewrites make the core's
  `#include "api/..."`-style paths relative, so the headers work from
  `mupen64plus/`.
- `compat/SDL/`: SDL headers the core compiles against.
- `smoke/main.c`: test program. It boots a generated ROM on the core's dummy
  plugins, checks that the CPU runs and that vertical interrupts arrive at a
  steady rate, and checks that a loaded save state replays the same frames.

## Build and release

The build and release tooling is shared by every `Core-*` repository and lives
in [Provenance-Emu/.github](https://github.com/Provenance-Emu/.github/tree/main/scripts/core),
at the commit pinned in `.github/workflows/package.yml`.

1. Update the submodule and `engine.json` together.
2. Merge to `master`. **Package XCFramework** builds every slice, links the
   test program for every architecture, runs it on macOS and again as a SwiftPM
   consumer, then releases that exact ZIP as the next patch version.

A merge that changes only CI, docs or `smoke/` releases nothing. For a minor or
major version, run **Package XCFramework** by hand on `master` with the tag
(`vMAJOR.MINOR.PATCH`); later merges count up from it. The first release,
v0.1.0, needs this once.

The release commit points `Package.swift` at the new archive and carries the
tag. It sits on no branch, so `Package.swift` on `master` keeps naming an older
release; depend on a version tag, not on the branch.

## License

Mupen64Plus is licensed under the GNU General Public License version 2
(`mupen64plus-core/LICENSES`, `mupen64plus-core/doc/gpl-license`). Both files
ship inside the XCFramework.
