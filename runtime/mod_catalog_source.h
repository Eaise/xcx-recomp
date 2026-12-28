// Where the list of mods (mod_catalog.h) gets its rows: the published set (mod_catalog.c, plain C) takes them from a CatSource,
// and the game's own one (mod_catalog_source.c) builds them from the mods folder, the library, the Lua runtime and the data
// mods on a thread of its own. A reader of the list needs mod_catalog.h only; this header is for the model's own files, for
// whoever turns the list on, and for tests.
#pragma once
#include "mod_catalog_card.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CAT_SETTINGS_MAX (CAT_MODS_MAX * 8)

// What a mod.json says that counts while the mod runs (mod_catalog_running.c; any thread), a bit each: CAT_TRAIT_CHEATS, its
// card lists the category Cheats, first or not. *live: the mod has parts that work as soon as it is switched on while the
// game runs, whatever its data tables wait for: rules ("logic") or features it turns on. 0 for a file that is not JSON, as
// cat_card_json reads it.
enum { CAT_TRAIT_CHEATS = 1u << 0 };
unsigned cat_card_traits(const char *json, size_t n, int *live);

// 1 when s holds q, case-blind for ASCII and Cyrillic letters (mod_catalog_query.c). "" is in nothing.
int cat_text_has(const char *s, const char *q);

// Where the rows come from. take runs on the reader's thread from cat_refresh: it copies a set newer than the last one it
// gave into rows / settings and returns 1, else 0 (nothing changes).
typedef struct {
    int (*take)(CatRow *rows, int *count, CatSetting *settings, int *setting_count);
} CatSource;
// Makes s the source of the rows (NULL: none, so no new rows come) and makes room for the published set. 0 without the memory for
// it: then there is no source.
int cat_source_use(const CatSource *s);

// Makes the mods folder, the library, the Lua runtime and the data mods the source: once, by the first one that wants the
// list, after the mods folder is known. It allocates all the list's memory, address space for about 85 MB of which only
// what is filled is used, and starts the thread that builds the rows, which sleeps while nobody asks for them. Until then the
// list is empty and costs nothing; without the memory it stays empty, and the log says so.
void cat_source_install(void);

#ifdef __cplusplus
}
#endif
