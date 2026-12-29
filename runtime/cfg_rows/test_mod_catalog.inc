// Test hooks of the mod catalog (docs/testing.md). Setting one turns the test hooks on.
// Rows: runtime/cfg_rows/README.md.
CFG_KEY("CATALOG_DUMP")         // 1: the log lists every mod the game knows once the list is built (runtime/mod_catalog_dump.c)
CFG_KEY("SAFE_START")           // 1: the safe start runs in a test boot too (runtime/mod_safestart.h); off otherwise
CFG_KEY("MOD_AUTO_UPDATE")      // <seconds>: mods update by themselves in a test boot too, that long after the world is up (runtime/mod_auto_update.c)
