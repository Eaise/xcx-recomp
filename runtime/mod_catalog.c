// The list of mods as its reader has it (mod_catalog.h): the published set, copied from a source (mod_catalog_source.h). In the
// game the source is mod_catalog_source.c (the mods folder, the library, the Lua runtime, the data mods); without one there
// are no rows and no memory is held. Plain C: no platform calls, so tests build it alone. Everything here runs on the reader's thread.
#include "mod_catalog_source.h"

#include <stdlib.h>
#include <string.h>

static CatRow *g_rows;             // CAT_MODS_MAX and CAT_SETTINGS_MAX of them, from the first source on
static CatSetting *g_settings;
static int g_count, g_setting_count;
static uint64_t g_generation;
static const CatSource *g_source;

// 1 when there is room for the published set.
static int rows_room(void) {
    if (!g_rows) g_rows = calloc(CAT_MODS_MAX, sizeof *g_rows);
    if (!g_settings) g_settings = calloc(CAT_SETTINGS_MAX, sizeof *g_settings);
    return g_rows && g_settings;
}

int cat_source_use(const CatSource *s) {
    g_source = s && rows_room() ? s : NULL;
    return !s || g_source;
}

void cat_refresh(void) {
    int n = 0, ns = 0;
    if (!g_source || !g_source->take(g_rows, &n, g_settings, &ns)) return;
    g_count = n < 0 ? 0 : n > CAT_MODS_MAX ? CAT_MODS_MAX : n;
    g_setting_count = ns < 0 ? 0 : ns > CAT_SETTINGS_MAX ? CAT_SETTINGS_MAX : ns;
    g_generation++;
}

uint64_t cat_generation(void) { return g_generation; }
int cat_count(void) { return g_count; }
const CatRow *cat_row(int i) { return i >= 0 && i < g_count ? &g_rows[i] : 0; }
int cat_setting_count(void) { return g_setting_count; }
const CatSetting *cat_setting(int i) { return i >= 0 && i < g_setting_count ? &g_settings[i] : 0; }

int cat_find(const char *id) {
    for (int i = 0; id && i < g_count; i++)
        if (!strcmp(g_rows[i].id, id)) return i;
    return -1;
}
