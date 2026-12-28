// runtime/mod_catalog_running.c for tests/mod_catalog_running_test.py: whether a mod in the catalog's Cheats category runs. The
// card reader is the real one; the mods' lists, the Lua host and the loader's verdicts are fed here.
#include "../runtime/builtin_mods.h"
#include "../runtime/mod_catalog_running.h"
#include "../runtime/mod_catalog_source.h"
#include "../runtime/mod_settings.h"
#include "../runtime/platform/platform.h"
#include "../runtime/romfs_mods.h"
#include "../runtime/ui_text.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed, checks, reads;
#define CHECK(c) (checks++, (c) ? (void)0 : (void)(failed++, printf("line %d: %s\n", __LINE__, #c)))

#define CHEATS "{\"card\": {\"category\": \"cheats\"}}"
#define SECOND "{\"card\": {\"category\": [\"gear\", \"cheats\"]}, \"settings\": {\"a\": [1, {}]}}"
#define PLAIN "{\"card\": {\"category\": [\"gear\", \"battle\"]}}"
#define RULES "{\"logic\": [{}], \"card\": {\"category\": \"cheats\"}}"

// ---- the mods folder and the lists
static struct { const char *id, *json; int on, unmet, changed; } mods[] = {
    {"first", CHEATS, 0, 0, 0}, {"second", SECOND, 0, 0, 0}, {"plain", PLAIN, 0, 0, 0}, {"rules", RULES, 0, 0, 0},
    {"lua", CHEATS, 0, 0, 0},   {"lua-plain", PLAIN, 0, 0, 0}, {"lua-off", CHEATS, 0, 0, 0},
};
#define N ((int)(sizeof mods / sizeof *mods))
static uint32_t gen = 1;
static int list_changed;
static int at(const char *id) {
    for (int i = 0; i < N; i++)
        if (!strcmp(mods[i].id, id)) return i;
    abort();
}
static void set(const char *id, int on) { mods[at(id)].on = on, gen++; }

uint32_t romfs_mods_generation(void) { return gen; }
int romfs_mods_list_changed(void) { return list_changed; }
int romfs_mod_changed(const char *id) { return mods[at(id)].changed; }
const char *romfs_mods_dir(void) { return "M"; }
// mod_catalog_paths.c asks these for a picture; no test here does
int cat_source_file(int row, const char *rel, char *out, size_t cap) { return (void)row, (void)rel, (void)out, (void)cap, 0; }
int cat_remote_path(const char *id, const char *rel, char *out, size_t cap) { return (void)id, (void)rel, (void)out, (void)cap, 0; }
int romfs_mods_unmet(const char *id, char *why, size_t cap) {
    if (why && cap) *why = 0;
    return mods[at(id)].unmet;
}
int romfs_mods_enabled(char (*ids)[65], int cap) {
    int n = 0;
    for (int i = 0; i < N && n < cap; i++)
        if (mods[i].on && !mods[i].unmet) snprintf(ids[n++], 65, "%s", mods[i].id);
    return n;
}
void plat_mutex_lock(PlatMutex *m) { (void)m; }
void plat_mutex_unlock(PlatMutex *m) { (void)m; }
static const char *unreadable;   // the mod whose mod.json can't be read
uint8_t *plat_file_read(const char *path, uint64_t *size) {
    char id[65] = "";
    reads++;
    if (sscanf(path, "M/%64[^/]/mod.json", id) != 1 || (unreadable && !strcmp(id, unreadable))) return NULL;
    const char *json = mods[at(id)].json;
    *size = strlen(json);
    return (uint8_t *)strcpy(malloc(strlen(json) + 1), json);
}
int builtin_mods_file(const char *id, const char *path, const unsigned char **data, size_t *size) {
    (void)id, (void)path, (void)data, (void)size;
    return 0;
}

// ---- the Lua mods that started
static const char *lua_ids[4];
static int lua_count;
static uint64_t lua_changes;
uint64_t mod_ui_changes(void) { return lua_changes; }
int mod_ui_running(char (*ids)[65], int cap) {
    for (int i = 0; i < lua_count && i < cap; i++) snprintf(ids[i], 65, "%s", lua_ids[i]);
    return lua_count;
}

// ---- the row store the card reader's files name: never asked here
int cat_count(void) { return 0; }
const CatRow *cat_row(int i) { (void)i; return NULL; }
int cat_setting_count(void) { return 0; }
const CatSetting *cat_setting(int i) { (void)i; return NULL; }
const char *menu_text(UiTextId id) { (void)id; return ""; }

static int logged;
void rt_log(const char *fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    putchar('\n');
    logged++;
}

static void card_reader(void) {
    static const struct { const char *json; int cheats, live; } t[] = {
        {CHEATS, 1, 0}, {SECOND, 1, 0}, {PLAIN, 0, 0}, {RULES, 1, 1},
        {"\xef\xbb\xbf" CHEATS, 1, 0},                                       // a byte order mark
        {"{\"card\": {\"category\": \"cheats\"}, \"features\": [\"a.b\"]}", 1, 1},
        {"{\"card\": {\"category\": \"cheats\"}, \"features\": [ ]}", 1, 0},
        {"{\"card\": {\"category\": \"cheats\"}", 0, 0},                      // not whole JSON: a plain card
        {"{\"card\": {\"category\": \"cheats\"}} x", 0, 0},
        {"{\"card\": {\"tags\": [\"cheats\"], \"x\": {\"category\": \"cheats\"}}}", 0, 0},
        {"{\"category\": \"cheats\", \"card\": 3}", 0, 0},                    // outside the card
        {"{\"card\": {\"category\": [\"nope\", 3, \"cheats\"]}}", 1, 0},
        {"{\"card\": {\"category\": \"Cheats\"}}", 0, 0},                     // ids are lower case, as the filter reads them
        {"[]", 0, 0}, {"", 0, 0},
    };
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) {
        int live = 7;
        const int got = (int)cat_card_traits(t[i].json, strlen(t[i].json), &live);
        if (got != t[i].cheats || live != t[i].live) printf("card %d: %d %d\n", (int)i, got, live);
        CHECK(got == t[i].cheats && live == t[i].live);
        // the same answer as the catalog's own card reader
        static CatRow r;
        cat_card_defaults(&r, "x");
        const int read = cat_card_json(&r, t[i].json, strlen(t[i].json), "en", NULL, NULL);
        CHECK(got == (read && (r.cats >> CAT_CATEGORY_CHEATS & 1u)));
    }
    int live = 7;
    CHECK(!cat_card_traits(NULL, 0, &live) && !live);
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "";
    if (!strcmp(what, "cards")) card_reader();
    else if (!strcmp(what, "data")) {   // game-file mods
        mods[at("plain")].on = 1;
        CHECK(!cat_cheats_running());
        int r = reads;
        for (int i = 0; i < 100; i++) CHECK(!cat_cheats_running());
        CHECK(reads == r);   // polled: no file read again
        set("first", 1);     // the tables are not read yet: this is what the game starts with
        CHECK(cat_cheats_running() && logged == 1);
        set("first", 0);
        CHECK(!cat_cheats_running());
        set("second", 1);    // its second category
        CHECK(cat_cheats_running());
        mods[at("second")].unmet = 1, gen++;   // left out
        CHECK(!cat_cheats_running());
        mods[at("second")].unmet = 0, gen++;
        CHECK(cat_cheats_running());
        list_changed = 1, set("second", 0);    // turned off after the tables were read: they stay
        CHECK(cat_cheats_running());
    } else if (!strcmp(what, "waits")) {   // turned on while the game runs
        CHECK(!cat_cheats_running());
        mods[at("first")].changed = 2;
        list_changed = 1, set("first", 1);     // all of it waits for the next start
        CHECK(!cat_cheats_running());
        mods[at("rules")].changed = 2;
        set("rules", 1);                       // its rules work at once
        CHECK(cat_cheats_running());
        set("rules", 0);
        CHECK(!cat_cheats_running());
        mods[at("second")].changed = 0;
        set("second", 1);                      // no data table: its files are used from now on
        CHECK(cat_cheats_running());
        set("second", 0);
        CHECK(!cat_cheats_running());
    } else if (!strcmp(what, "lua")) {
        lua_ids[0] = "lua-plain", lua_ids[1] = "lua", lua_count = 2;   // lua-off is not among the started ones
        CHECK(cat_cheats_running());
        mods[at("lua")].unmet = 1, gen++;      // its mod.json is left out: the script changes nothing
        CHECK(!cat_cheats_running());
        mods[at("lua")].unmet = 0, gen++;
        CHECK(cat_cheats_running());
    } else if (!strcmp(what, "lua-off")) {     // switched on for the next start, or past the limit: not started
        lua_ids[0] = "lua-plain", lua_count = 1;
        CHECK(!cat_cheats_running());
        gen++;                                 // the lists have lua-off, and its script doesn't run
        CHECK(!cat_cheats_running());
    } else if (!strcmp(what, "lua-play")) {    // scripts start and stop while the game runs, after the lists changed
        lua_ids[0] = "lua-plain", lua_count = 1;
        CHECK(!cat_cheats_running());
        gen++;
        CHECK(!cat_cheats_running());          // not started yet
        lua_ids[1] = "lua", lua_count = 2, lua_changes++;
        CHECK(cat_cheats_running() && logged == 1);
        int r = reads;
        for (int i = 0; i < 100; i++) lua_changes++, CHECK(cat_cheats_running());
        CHECK(reads == r);                     // the same scripts: no file read again
        mods[at("lua")].json = PLAIN, gen++;   // its file is edited while it runs
        CHECK(cat_cheats_running());
        lua_count = 1, lua_changes++;
        CHECK(!cat_cheats_running());
        lua_count = 2, lua_changes++;          // started again, now without the category
        CHECK(!cat_cheats_running());
        mods[at("lua-plain")].json = CHEATS, gen++;   // an update in play: a stop and a start in one look
        CHECK(cat_cheats_running());
    } else if (!strcmp(what, "unread")) {      // a card that can't be read says nothing, and stops nothing
        unreadable = "first";
        mods[at("first")].on = 1, mods[at("second")].on = 1;
        CHECK(cat_cheats_running());
        set("second", 0);
        CHECK(!cat_cheats_running());
    } else return 2;
    printf("%s: %d checks, %d failed\n", what, checks, failed);
    return failed != 0;
}
