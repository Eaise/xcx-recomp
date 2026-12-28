// The two programs that make a mod's library, Clang and wasm2c, among XCX Setup's own files on this PC. No other compiler is looked for:
// Setup's is the one that built the game, so it fits it.
#pragma once
#include "wasm_build.h"

typedef struct {
    WasmTools tools;
    char from[1300];    // the Setup folder, or its .AppImage: its programs must be unpacked first (wasm_setup_unpack)
    int packed;
} WasmSetup;

enum { WASM_SETUP_NONE, WASM_SETUP_OLD, WASM_SETUP_OK, WASM_SETUP_BROKEN };   // OLD: a Setup without wasm2c, from before the game made mods ready
// Looks beside the game (some file sizes, nothing runs): where "setup" in xcx-install.json says, the folder the game
// lies in, the game's own, and what the in-game update downloaded. old: the ids of AppImages known to be OLD, a line each.
int wasm_setup_find(const char *game, const char *old, WasmSetup *t);
// An AppImage's programs into the folder dir, and the paths to them: OLD, OK (also for a Setup that needs none of it) or BROKEN, which
// a stopped one is too.
int wasm_setup_unpack(WasmSetup *t, const char *dir, int (*stop)(void));
