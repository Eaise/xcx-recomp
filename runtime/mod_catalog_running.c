// What the mods that run in this session mean for all of it (mod_catalog_running.h). It reads the mods' cards itself: the
// catalog's rows are built only while its window is in use, on the menu's side.
#include "mod_catalog_running.h"

#include "builtin_mods.h"
#include "host.h"
#include "mod_catalog_source.h"
#include "mod_limits.h"
#include "mod_settings.h"
#include "platform/platform.h"
#include "romfs_mods.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Whether mod id's mod.json puts it in Cheats; *live as cat_card_traits gives it. A built-in mod's card is the one this
// build ships. A file that can't be read says nothing.
static int is_cheat(const char *id, int *live) {
    const unsigned char *own = NULL;
    size_t own_size = 0;
    *live = 0;
    if (builtin_mods_file(id, "mod.json", &own, &own_size)) return (cat_card_traits((const char *)own, own_size, live) & CAT_TRAIT_CHEATS) != 0;
    const char *root = romfs_mods_dir();
    char path[4300];
    uint64_t size = 0;
    if (!root || snprintf(path, sizeof path, "%s/%s/mod.json", root, id) >= (int)sizeof path) return 0;
    char *file = (char *)plat_file_read(path, &size);
    const int is = file && size <= MOD_LIMIT_JSON_BYTES && (cat_card_traits(file, (size_t)size, live) & CAT_TRAIT_CHEATS);
    free(file);
    return is;
}

// ---- script mods: they start and stop while the game runs too (runtime/mods.c). The cards are read when the mods changed or
// another script runs; one that was in Cheats when it started stays so while it runs, whatever its file says since. A script
// whose mod.json is left out as a data mod changes nothing (mod_game_let_in), so that is asked at each look.
static const char *script_running(int mods_changed) {
    static char ids[MOD_UI_MAX][65], now[MOD_UI_MAX][65];   // in the order of the script host's list
    static unsigned char cheat[MOD_UI_MAX], fresh[MOD_UI_MAX];
    static int count;
    const int n = mod_ui_running(now, MOD_UI_MAX);
    int same = n == count && !mods_changed;
    for (int i = 0; i < n && same; i++) same = !strcmp(ids[i], now[i]);
    if (!same) {
        for (int i = 0, live; i < n; i++) {
            fresh[i] = (unsigned char)is_cheat(now[i], &live);
            for (int k = 0; k < count; k++)
                if (!strcmp(ids[k], now[i])) fresh[i] |= cheat[k];
        }
        memcpy(ids, now, sizeof ids), memcpy(cheat, fresh, sizeof cheat), count = n;
    }
    for (int i = 0; i < count; i++)
        if (cheat[i] && !romfs_mods_unmet(ids[i], NULL, 0)) return ids[i];
    return NULL;
}

// ---- game-file mods
static const char *data_running(void) {
    static char ids[ROMFS_MODS_MAX][65], started[65], now[65];   // started: one the game started with, "" for none
    const int n = romfs_mods_enabled(ids, ROMFS_MODS_MAX);
    // the list is still the one the data tables were read with, or they are not read yet: these are what runs. Once it
    // changed, what the game started with stays as it was last seen.
    const int start = !romfs_mods_list_changed();
    if (start) started[0] = 0;
    now[0] = 0;
    for (int i = 0; i < n && !started[0] && !now[0]; i++) {
        int live;
        if (!is_cheat(ids[i], &live)) continue;
        if (start) memcpy(started, ids[i], sizeof started);
        else if (live || romfs_mod_changed(ids[i]) != 2) memcpy(now, ids[i], sizeof now);   // 2: its data tables wait for the next start
    }
    return started[0] ? started : now[0] ? now : NULL;
}

int cat_cheats_running(void) {
    static PlatMutex lock = PLAT_MUTEX_INIT;   // the first call to come after a change looks, the others wait for it
    static uint32_t mods_seen;
    static uint64_t scripts_seen;
    static int looked, running;
    static const char *script, *data;
    plat_mutex_lock(&lock);
    const uint32_t mods = romfs_mods_generation();
    const uint64_t scripts = mod_ui_changes();   // a script starts or stops some time after the mods changed
    const int changed = !looked || mods != mods_seen;
    if (changed || scripts != scripts_seen) {
        script = script_running(changed);
        if (changed) data = data_running();   // the mod files only when the mods changed
        const char *id = script ? script : data;
        if (id && !running) rt_log("mod catalog: %s is in the Cheats category and runs: achievements count as Casual", id);
        running = id != NULL;
        looked = 1, mods_seen = mods, scripts_seen = scripts;
    }
    const int now = running;
    plat_mutex_unlock(&lock);
    return now;
}
