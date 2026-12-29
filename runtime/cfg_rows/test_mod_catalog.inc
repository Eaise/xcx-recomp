// The test hook of the list of mods (docs/testing.md). Setting it turns the test hooks on.
// Rows: runtime/cfg_rows/README.md.
CFG_KEY("CATALOG_DUMP")         // 1: the log lists every mod the game knows once the list is built (runtime/mod_catalog_dump.c)
CFG_KEY("SAFE_START")           // 1: the safe start runs in a test boot too (runtime/mod_safestart.h); off otherwise
