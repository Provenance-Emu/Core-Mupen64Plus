# SDL compatibility headers

Compile-time only: the engine includes these instead of the real SDL. They are
copied from Provenance's `Cores/Mupen64Plus/Sources/Compatibility/SDL` (SDL 2
headers under the zlib license, plus OpenEmu's BSD-licensed `SDL.h` shim) and
are not installed in the XCFramework.

The SDL functions the engine calls (`SDL_CreateMutex`, `SDL_CreateThread`,
`SDL_GetTicks` and the rest) are left for the app to define. Provenance's
`SDLStubs.m` defines them, and `smoke/main.c` does the same with pthreads.
