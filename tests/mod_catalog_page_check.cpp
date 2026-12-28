// A mod's page (runtime/ui/catalog_page.cpp) and the footer (catalog_kit.cpp) drawn headless by ImGui on made-up rows, for
// tests/mod_catalog_page_test.py: the pictures, the switch, Compatibility, the notes for a mod's author,
// the tutorial, and hints that need more room than there is. What is on screen is read from the texts ImGui draws (the test builds imgui_draw.cpp with a call of
// ui_spy in ImDrawList::AddText). Prints "ok <n>" or a "FAIL <check>" per failure.
#include "../runtime/ui/catalog_page.cpp"
#include "../runtime/ui/catalog_readme.cpp"
extern "C" {
#include "input_glyphs.h"
#include "tutorials.h"
}
#include "ui/game_font.h"

#include <stdarg.h>
#include <map>
#include <string>

// ---- what ImGui drew in the last frame
struct Drawn { std::string text; float x, y; bool in_clip; };
static std::vector<Drawn> drawn;
extern "C" void ui_spy(const char *b, const char *e, float x, float y, int in_clip) {
    drawn.push_back({e ? std::string(b, e) : std::string(b), x, y, in_clip != 0});
}
static const Drawn *find_text(const char *t) {
    for (const Drawn &d : drawn)
        if (d.text.find(t) != std::string::npos) return &d;
    return NULL;
}
static float y_of(const char *t) {
    const Drawn *d = find_text(t);
    return d ? d->y : -1;
}
static bool seen(const char *t) { return find_text(t) != NULL; }
// Drawn where it can be seen, not scrolled or cut away.
static bool in_view(const char *t) {
    for (const Drawn &d : drawn)
        if (d.in_clip && d.text.find(t) != std::string::npos) return true;
    return false;
}
// The same in everything drawn, a text that was wrapped put together again.
static bool says(const char *t) {
    std::string all;
    for (const Drawn &d : drawn) all += (all.empty() || all.back() == ' ' ? "" : " ") + d.text;
    return all.find(t) != std::string::npos;
}
static int times(const char *t) {
    int n = 0;
    for (const Drawn &d : drawn) n += d.text.find(t) != std::string::npos;
    return n;
}

// ---- the rows and the rest of the game, made up
static CatRow rows[6];
static int row_count, note_reads;
static uint64_t gen = 1;
static ModNotes notes;
static std::string lang = "en";
static std::map<std::string, int64_t> pictures;   // the mod's folder: a picture's path and its size
static std::string readme, changelog, changelog_zh;
static int opened;           // how often a document was opened
static int64_t file_time;    // their date
extern "C" {
uint64_t cat_generation(void) { return gen; }
int cat_count(void) { return row_count; }
const CatRow *cat_row(int i) { return i >= 0 && i < row_count ? &rows[i] : NULL; }
int cat_find(const char *id) {
    for (int i = 0; i < row_count; i++)
        if (!strcmp(rows[i].id, id)) return i;
    return -1;
}
static int marks;
void cat_row_seen(int row) { marks++, rows[row].flags &= ~(unsigned)(CAT_F_NEW | CAT_F_UPDATED), gen++; }
int cat_notes_read_disk(const char *, ModNotes *out) { return note_reads++, *out = notes, notes.count; }
void cat_note_text(const ModNote *n, char *out, size_t cap) { snprintf(out, cap, "Note %s.", n->a); }
void cat_note_place(const ModNote *n, char *out, size_t cap) { snprintf(out, cap, "mod.json, line %d", n->line); }
int cat_picture_path(int, const char *rel, char *out, size_t cap) { return pictures.count(rel) ? snprintf(out, cap, "%s", rel), 1 : 0; }
static int one_language, asked_folders;
void mod_language_add_mod(ModLanguages *l, const char *) { asked_folders++, l->langs = one_language; }
int mod_language_line(const ModLanguages *l, char *out, size_t cap) { return l->langs ? snprintf(out, cap, "only Japanese") : (*out = 0); }
static std::string status;   // the mod's line about the loaded save
int mod_status_line(const char *, char *out, size_t cap) { return snprintf(out, cap, "%s", status.c_str()); }
int cat_set_on(int, int) { return 0; }
int cat_set_on_part(int, int) { return 0; }
static CatSetting parts[8];   // the parts of rows[0] that are here
static int part_count;
int cat_setting_count(void) { return part_count; }
const CatSetting *cat_setting(int i) { return i >= 0 && i < part_count ? &parts[i] : NULL; }
static std::string card;   // the mod's mod.json, for its credits
static int card_reads, sheets_asked;
static int64_t card_time;
static std::string *document(const char *name) {
    std::string *d = !strcmp(name, "README.md") ? &readme : !strcmp(name, "CHANGELOG.md") ? &changelog : !strcmp(name, "CHANGELOG.zh-Hans.md") ? &changelog_zh : NULL;
    return d && d->size() ? d : NULL;
}
int plat_file_stat(const char *p, int64_t *size, int64_t *mtime_ns) {
    const std::string *d = document(p);
    return *size = (int64_t)(d ? *d : card).size(), *mtime_ns = d ? file_time : card_time, 1;
}
int cat_source_file(int, const char *name, char *out, size_t cap) { return (!strcmp(name, "mod.json") && card.size()) || document(name) || pictures.count(name) ? snprintf(out, cap, "%s", name), 1 : 0; }
int plat_exe_path(char *, size_t) { return 0; }
void plat_file_close(PlatFile *) {}
int plat_file_id(PlatFile *f, PlatFileId *id) { return id->size = ((std::string *)f)->size(), 1; }
PlatFile *plat_file_open(const char *p) { return opened++, (PlatFile *)document(p); }
int64_t plat_file_pread(PlatFile *f, void *buf, uint32_t n, uint64_t off) { return (int64_t)((std::string *)f)->copy((char *)buf, n, off); }
int plat_file_write_atomic(const char *, const void *, size_t) { return 1; }
const char *cfg_value(const char *) { return lang.c_str(); }
unsigned cfg_version(void) {   // a new one with each language, so the menu reads it again
    static std::string was;
    static unsigned v = 1;
    return was != lang ? was = lang, ++v : v;
}
int cat_card_path_ok(const char *) { return 1; }
const char *ov_language(void) { return "en-US"; }
const char *plat_ui_language(void) { return "en"; }
int plat_font_path(const char *, char *out, size_t cap) { return snprintf(out, cap, "font.ttf"), 1; }   // Chinese is only picked with a font
uint8_t *plat_file_read(const char *, uint64_t *n) {
    char *t = (char *)malloc(card.size() + 1);
    card_reads++, memcpy(t, card.c_str(), card.size() + 1), *n = card.size();
    return (uint8_t *)t;
}
int64_t plat_file_size(const char *p) { return !strcmp(p, "font.ttf") ? 1000 : pictures.count(p) ? pictures[p] : -1; }
void rt_log(const char *, ...) {}
static std::vector<std::string> tut_text, tut_picture;   // the pages of the mod's tutorial (tutorial_view)
static std::string tut_title;
static int tut_reads;
int tutorial_view(const char *, TutorialView *v) {
    memset(v, 0, sizeof *v), tut_reads++;
    for (size_t i = 0; i < tut_text.size(); i++) snprintf(v->picture[i], sizeof v->picture[i], "%s", tut_picture[i].c_str());
    return v->npages = (int)tut_text.size();
}
const char *tutorial_view_text(const TutorialView *, int page) { return page < 0 ? tut_title.empty() ? NULL : tut_title.c_str() : tut_text[page].c_str(); }
static int glyph_source;   // whose icons were asked for
void input_glyph_snapshot(int *source, int *family, int *layout, InputMap *map) { *source = GLYPH_SOURCE_NONE, *family = *layout = 0, memset(map, 0, sizeof *map); }
int glyph_style_setting(void) { return GLYPH_AUTO; }
int glyph_appearance_setting(void) { return 0; }
void glyph_decide_symbol_set(int, int source, int, int, const InputMap *, int, int16_t art[GLYPH_SYMBOLS]) {
    glyph_source = source;
    for (int i = 0; i < GLYPH_SYMBOLS; i++) art[i] = -1;
}
}
static std::map<std::string, int> asked;   // the pictures the page asked the loader for
CatCover catalog_picture(const char *p, int) { return asked[p]++, CatCover{}; }
static std::map<std::string, int> ahead;
void catalog_picture_ahead(const char *p, int) { ahead[p]++; }
static std::string bad_picture;   // the loader could not read it
const char *catalog_picture_note(const char *p) { return !bad_picture.empty() && bad_picture == p ? "not a PNG or JPEG" : ""; }
bool spoils_panel_icons(void) { return sheets_asked++, true; }
int game_icons_count(int) { return 0; }   // no picture of a button: its name on a cap, which the check reads
int game_icon_draw(ImDrawList *, int, int, ImVec2, ImVec2, ImU32) { return 0; }
int game_glyph_draw(ImDrawList *, int, ImVec2, ImVec2, ImU32) { return 0; }
static int more_bys;
void catalog_window_more_by(const char *) { more_bys++; }

#include "menu_pad_last_stub.h"

static float left_stick_y;   // up +y
static int left_stick_dir;   // it holds a D-pad direction
extern "C" int menu_left_stick(float *x, float *y) { return *x = 0, *y = left_stick_y, left_stick_dir; }

// ---- driving it
static int checks, failures;
static void check(bool yes, const char *name) {
    checks++;
    if (!yes) failures++, printf("FAIL %s\n", name);
}
static float width = 1280, height = 2000;   // tall: every row of the right pane is in view
static int toggles;
static void toggle(int) { toggles++; }
static kit::CardCover cover_of(const CatRow *) { return {}; }
static int presses;
static bool bar_shown;   // a button of the window, over the page
static bool box_asked;   // a box the window draws over the page (its confirm)
static int box_yes;
static void a_box() {
    if (box_asked) ImGui::OpenPopup("##box"), box_asked = false;
    if (!kit::box_begin("##box", 760, 0.8f)) return;
    const bool yes = kit::choice("Box yes", 0.8f, true, 300), no = kit::choice("Box no", 0.8f, false, 300);
    box_yes += yes;
    if (yes || no) ImGui::CloseCurrentPopup();
    kit::box_end();
}
static void frame() {
    drawn.clear();
    ImGui::NewFrame();
    menu_pad_frame();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(width, height));
    ImGui::Begin("##w", NULL, ImGuiWindowFlags_NoDecoration);
    if (bar_shown && ImGui::Button("Over the page")) presses++;
    catalog_page_draw(0.8f, true, height - 100, toggle, cover_of);
    a_box();
    kit::Hint h[12];
    kit::footer(h, catalog_page_hints(h, 12), 0.8f, true);
    ImGui::End();
    ImGui::Render();
}
static void frames(int n) { while (n--) frame(); }
static void press(ImGuiKey k) {
    ImGui::GetIO().AddKeyEvent(k, true);
    frames(2);
    ImGui::GetIO().AddKeyEvent(k, false);
    frames(3);
}
static void hold(ImGuiKey k, int n) {   // n frames of 1/60 s
    ImGui::GetIO().AddKeyEvent(k, true);
    frames(n);
    ImGui::GetIO().AddKeyEvent(k, false);
    frames(3);
}
static const ImGuiKey A = ImGuiKey_GamepadFaceDown, RIGHT = ImGuiKey_GamepadDpadRight, LEFT = ImGuiKey_GamepadDpadLeft,
                      UP = ImGuiKey_GamepadDpadUp, DOWN = ImGuiKey_GamepadDpadDown, Y = ImGuiKey_GamepadFaceLeft;
static CatRow *start(const char *id, unsigned flags) {
    row_count = 1, gen++, note_reads = 0;
    CatRow *r = &rows[0];
    memset(r, 0, sizeof *r);
    snprintf(r->id, sizeof r->id, "%s", id), snprintf(r->name, sizeof r->name, "The Mod");
    r->flags = flags, r->source = CAT_SRC_IMPORTED, r->on = 1, r->hue = -1;
    memset(&notes, 0, sizeof notes);
    pictures.clear(), asked.clear(), card.clear(), status.clear(), readme.clear(), changelog.clear(), changelog_zh.clear();
    return r;
}
static void click(float x, float y) {
    ImGuiIO &io = ImGui::GetIO();
    io.AddMousePosEvent(x, y), frames(2);
    io.AddMouseButtonEvent(0, true), frames(2);
    io.AddMouseButtonEvent(0, false), frames(3);
}
static void note_add(int severity, const char *text) {
    ModNote *n = &notes.note[notes.count++];
    n->severity = (uint8_t)severity, n->times = 1, n->line = notes.count;
    snprintf(n->a, sizeof n->a, "%s", text);
}
static void open() { catalog_page_open(0); frames(4); }

// NEW and UPDATED: gone from the rows as the page shows, and on the page until it is left.
static void a_tag_lasts_the_visit() {
    CatRow *r = start("kit", CAT_F_DATA | CAT_F_NEW);
    catalog_page_open(0);
    check(r->flags & CAT_F_NEW, "not before it is drawn: the window keeps its list first");
    frames(4), gen++, frames(4);
    check(!(r->flags & CAT_F_NEW) && seen("NEW"), "NEW stays on the page while it is open");
    open();
    check(!seen("NEW"), "and is gone the next time");
    r = start("kit", CAT_F_DATA | CAT_F_UPDATED);
    open();
    check(!(r->flags & CAT_F_UPDATED) && seen("UPDATED"), "UPDATED too");
    catalog_page_close(), open();
    check(!seen("UPDATED"), "gone the next time");
    r->flags |= CAT_F_UPDATED, gen++, frames(4);
    check(!(r->flags & CAT_F_UPDATED) && !seen("UPDATED"), "an update that lands under the open page is seen at once");
    const int before = marks;
    frames(20);
    check(marks == before, "nothing is asked while the rows stay the same");
}

static ImGuiWindow *window_of(const char *name) {   // a child of the page
    for (ImGuiWindow *w : GImGui->Windows)
        if (w->WasActive && strstr(w->Name, name)) return w;
    return NULL;
}
static float body_y() { return window_of("##tab_body")->Scroll.y; }

static void stick(ImGuiKey k, float v, int n) {
    ImGui::GetIO().AddKeyAnalogEvent(k, v > 0.1f, v);
    frames(n);
    ImGui::GetIO().AddKeyAnalogEvent(k, false, 0);
    frames(3);
}

// A picture past a limit is never loaded, and a mod put in by hand says why, with the size and the limit.
static void pictures_past_a_limit() {
    const int64_t KB = 1024;
    CatRow *r = start("over", CAT_F_DATA);
    snprintf(r->cover, sizeof r->cover, "cover.jpg"), r->shot_count = 2;
    snprintf(r->shots[0], sizeof r->shots[0], "one.jpg"), snprintf(r->shots[1], sizeof r->shots[1], "two.jpg");
    readme = "# Over\n\n![a](big.jpg)\n\n![b](fits.jpg)\n\n![c](one.jpg)\n", changelog = "# 1.0\n\n![d](log.jpg)\n";
    pictures = {{"cover.jpg", 300 * KB + 1}, {"one.jpg", 500 * KB}, {"two.jpg", 612 * KB}, {"big.jpg", 1229 * KB}, {"fits.jpg", 500 * KB},
                {"log.jpg", 501 * KB}};
    open();
    check(says("For the mod's author: cover.jpg: cover is 301 KB, over the 300 KB limit: skipped"), "the cover's line");
    check(says("For the mod's author: two.jpg: picture is 612 KB, over the 500 KB limit: skipped"), "a gallery picture's line");
    check(says("For the mod's author: big.jpg: picture is 1.3 MB, over the 500 KB limit: skipped"), "a README picture's line");
    check(says("For the mod's author: log.jpg: picture is 501 KB, over the 500 KB limit: skipped"), "a changelog picture's line");
    check(times("For the mod's author") == 4, "and none for the ones that fit");
    check(!asked.count("cover.jpg") && !asked.count("two.jpg") && !asked.count("big.jpg"), "none of them is asked for");
    check(asked.count("one.jpg") && asked.count("fits.jpg"), "the ones at the limit are");
    r->source = CAT_SRC_LIBRARY, gen++;
    frames(3);
    check(!seen("For the mod's author"), "a library mod's page says nothing of it");

    r = start("total", CAT_F_DATA);
    snprintf(r->cover, sizeof r->cover, "c.jpg"), r->shot_count = 8;
    pictures["c.jpg"] = 96 * KB;
    for (int i = 0; i < 8; i++) {
        snprintf(r->shots[i], sizeof r->shots[i], "g%d.jpg", i);
        pictures[r->shots[i]] = 500 * KB;   // 4096 KB with the cover
    }
    open();
    check(!seen("For the mod's author") && asked.count("g7.jpg"), "4 MB together are fine");
    pictures["c.jpg"] = 96 * KB + 1, asked.clear();
    open();
    check(says("g7.jpg: past the mod's 4 MB of pictures: skipped") && !asked.count("g7.jpg"), "a byte more: the last one is left out");

    r = start("total-readme", CAT_F_DATA);
    r->shot_count = 8;
    for (int i = 0; i < 8; i++) {
        snprintf(r->shots[i], sizeof r->shots[i], "g%d.jpg", i);
        pictures[r->shots[i]] = i == 7 ? 96 * KB : 500 * KB;   // 3596 KB
    }
    readme = "# Total\n\n![a](g0.jpg)\n\n![b](last.jpg)\n\n![b](last.jpg)\n\n![c](past.jpg)\n\n![d](g1.jpg)\n";
    pictures["last.jpg"] = 500 * KB, pictures["past.jpg"] = 1;   // 4 MB, then a byte more
    open();
    check(times("For the mod's author") == 1 && says("past.jpg: past the mod's 4 MB of pictures: skipped"), "each file counts once, up to 4 MB");
    check(asked.count("last.jpg") && asked.count("g1.jpg") && !asked.count("past.jpg"), "only the one past it is left out");
    start("quiet", CAT_F_DATA);
}

static void author_notes() {
    start("quiet", CAT_F_DATA);
    open();
    check(!seen("For the mod's author"), "no notes: nothing at all");
    check(note_reads == 1, "read once");
    frames(20);
    check(note_reads == 1, "and not again while the page is open");
    card = "{}";   // from here on its folder has a mod.json
    gen++, frames(2);
    check(note_reads == 2 && card_reads, "again when its mod.json changed");
    const int reads = card_reads;
    for (int i = 0; i < 5; i++) gen++, frames(2);
    check(note_reads == 2 && card_reads == reads, "rows built anew with nothing changed: no file is read again");
    card_time++, gen++, frames(2);
    check(note_reads == 3 && card_reads == reads + 1, "saved again, the same length: read");
    rows[0].on = 0, gen++, frames(2);
    check(note_reads == 4, "its row changed: read");
    open();
    check(note_reads == 5, "opened again: read");

    start("few", CAT_F_DATA);
    note_add(MOD_NOTE_INFO, "info1"), note_add(MOD_NOTE_WARN, "warn1"), note_add(MOD_NOTE_ERROR, "err1"), note_add(MOD_NOTE_WARN, "warn2"),
        note_add(MOD_NOTE_ERROR, "err2");
    open();
    check(times("For the mod's author") == 1, "one heading");
    check(seen("mod.json, line 3") && seen("Note err1."), "the place and the sentence");
    const char *want[] = {"err1", "err2", "warn1", "warn2", "info1"};
    bool order = true;
    for (int i = 0; i < 5; i++) order &= seen(want[i]);
    for (int i = 1; order && i < 5; i++) order &= y_of(want[i - 1]) < y_of(want[i]);
    check(order, "errors first, then warnings, then the rest, in the file's order");
    check(y_of("mod.json, line 3") < y_of("Note err1."), "the place is over its sentence");
    check(!seen("more"), "five fit: no row to open");
    g_tab = TAB_CREDITS;
    frames(3);
    check(!seen("For the mod's author"), "on the Overview only");

    start("many", CAT_F_DATA);
    for (int i = 0; i < 9; i++) {
        char t[16];
        snprintf(t, sizeof t, "n%d", i);
        note_add(i == 8 ? MOD_NOTE_ERROR : MOD_NOTE_WARN, t);
    }
    notes.more = 3;
    open();
    check(times("Note ") == 5 && seen("Note n8."), "five of nine, the error among them");
    check(seen("Show 4 more") && !seen("and 3 more"), "a row for the others");
    press(RIGHT), press(DOWN);
    press(A);
    check(times("Note ") == 9 && seen("and 3 more"), "a pad opens it; what found no room is counted at the end");
    press(A);
    check(times("Note ") == 5 && seen("Show 4 more"), "and closes it");
    press(A);
    start("other", CAT_F_DATA);
    for (int i = 0; i < 7; i++) note_add(MOD_NOTE_WARN, "x");
    open();
    check(times("Note ") == 5, "another mod starts closed");

    // for whom: a mod put in by hand only
    const unsigned not_for[] = {CAT_F_DATA | CAT_F_BUILTIN, CAT_F_AVAILABLE};
    for (unsigned f : not_for) {
        start("not-by-hand", f);
        note_add(MOD_NOTE_ERROR, "err");
        open();
        check(!seen("Note err") && !note_reads, "no notes on ours or one that isn't installed");
    }
    for (int source : {CAT_SRC_LIBRARY, CAT_SRC_NEXUS, CAT_SRC_GAMEBANANA}) {
        start("from-library", CAT_F_DATA)->source = source;
        note_add(MOD_NOTE_ERROR, "err");
        open();
        check(!seen("Note err") && !note_reads, "none on what the library installed or a mod from a site");
    }
}

// What a mod doesn't have isn't there: no key for a tutorial, no tile that only says it is included.
static void nothing_is_said_of_what_is_missing() {
    CatRow *r = start("bare", CAT_F_DATA | CAT_F_BUILTIN);
    snprintf(r->author, sizeof r->author, "Someone"), snprintf(r->points[0], sizeof r->points[0], "One point"), r->point_count = 1;
    for (int hue : {-1, 40}) {
        r->hue = hue;
        open();
        check(seen("One point") && !seen("Adds to the game") && !seen("ADDS TO"), "only included: no tiles");
    }
    check(!seen("Show me how"), "no tutorial: no key for one");
    r->flags = CAT_F_DATA | CAT_F_NO_FILES | CAT_F_LUA, r->hue = -1, gen++;
    frames(3);
    check(seen("Adds to the game") && seen("Runs a script while you play.") && !seen("Changes the game's data files."), "code is told, once");
    r->flags = CAT_F_DATA | CAT_F_BUILTIN | CAT_F_TUTORIAL, r->hue = -1, gen++;
    frames(3);
    check(seen("Adds to the game") && seen("Included with XCX Recomp") && seen("Show me how"), "with something else to say it is one of the tiles");
    r->flags &= ~(unsigned)CAT_F_TUTORIAL, gen++;
    g_tab = TAB_CREDITS;
    frames(3);
    check(seen("Made by") && seen("Someone"), "the author");
    r->author[0] = 0, gen++;
    frames(3);
    check(!seen("Made by") && seen("doesn't say who made it"), "nobody named: one line says so");
    snprintf(r->author, sizeof r->author, "Someone"), gen++;
    g_tab = TAB_OVERVIEW;
    frames(3);
    press(ImGuiKey_GamepadR2);
    check(g_tab == TAB_CHANGELOG, "RT: the next tab");
    press(ImGuiKey_GamepadL2), press(ImGuiKey_GamepadL2);
    check(g_tab == TAB_CREDITS, "LT: the one before, round the end");
    press(ImGuiKey_Z);
    check(g_tab == TAB_CHANGELOG, "Z: the tab before");
    press(ImGuiKey_C);
    check(g_tab == TAB_CREDITS, "C: the next");
    const int before = more_bys;
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    for (ImGuiKey k : {ImGuiKey_Z, ImGuiKey_C, ImGuiKey_M, ImGuiKey_C}) press(k);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false);
    check(g_tab == TAB_CREDITS && more_bys == before, "with Ctrl they are none of the page's keys");
}

// Credits: the author, the card's groups in the menu's words or its own, and the links.
static void credits_and_links() {
    CatRow *r = start("credits", CAT_F_DATA);
    snprintf(r->author, sizeof r->author, "Someone"), snprintf(r->link_source, sizeof r->link_source, "https://example.org/source");
    card = "{\"credits\": [{\"group\": \"testers\", \"names\": [\"Ann\", \"Bo\"], \"line\": \"Played it twice\"}, {\"group\": \"Sheet music\", \"names\": [\"Cy\"]}]}";
    open();
    g_tab = TAB_CREDITS, frames(3);
    check(seen("Someone") && seen("Testers") && seen("Ann") && seen("Bo") && seen("Played it twice"), "a group the menu knows");
    check(seen("Sheet music") && seen("Cy"), "one of the mod's own");
    check(says("https://example.org/source"), "a link is there to read");
    std::string many, one(64, 'n');   // as many names as a group takes, each as long as one may be
    for (int i = 0; i < CAT_CREDIT_NAMES; i++) one[0] = (char)('a' + i), many += (i ? ", \"" : "\"") + one + "\"";
    card = "{\"credits\": [{\"group\": \"testers\", \"names\": [" + many + "]}]}", gen++, frames(3);
    one.resize(20);   // a name longer than the line is broken on the way
    check(says(one.c_str()), "the last of the names is there too");
    card = "not json", gen++, frames(3);
    check(seen("Someone") && !seen("Testers"), "a mod.json that can't be read: the author alone");
}

// Included, where it is from, Save safe: the chips. Not on the card (tests/mod_catalog_grid_check.cpp).
static void chips_say_where_it_is_from() {
    CatRow *r = start("chips", CAT_F_DATA | CAT_F_BUILTIN);
    r->source = CAT_SRC_BUILTIN;
    open();
    check(seen("Included") && !seen("Save safe"), "one of ours");
    r->saves_safe = 1, gen++, frames(3);
    check(seen("Save safe"), "saves work without it, as its mod.json says");
    r->flags = CAT_F_DATA, r->source = CAT_SRC_NEXUS, gen++, frames(3);
    check(!seen("Included") && seen("From Nexus Mods"), "one from a site");
}

// The bar's line under On / Off: what the switch means here.
static void the_switch_has_its_line() {
    CatRow *r = start("switch", CAT_F_DATA | CAT_F_BUILTIN);
    toggles = 0;
    open();
    check(seen("can't be removed"), "on, one of ours: it can't be removed");
    r->on = 0, gen++;
    frames(3);
    check(seen("turns it on"), "off: what turns it on");
    press(ImGuiKey_GamepadFaceUp), press(ImGuiKey_Space);
    check(toggles == 2, "X and Space do");
    r->health = CAT_HEALTH_BLOCKED, snprintf(r->health_why, sizeof r->health_why, "Needs core: not installed"), gen++;
    frames(3);
    check(seen("Needs core: not installed") && seen("see Compatibility") && !seen("turns it on"), "one that can't turn on: why");
    r->flags = CAT_F_AVAILABLE, r->health = CAT_HEALTH_OK, r->health_why[0] = 0, gen++;
    frames(3);
    press(ImGuiKey_GamepadFaceUp);
    check(seen("Not installed") && toggles == 2, "one that isn't here has no switch");
}

static void a_refusal_is_a_line() {
    start("refused", CAT_F_DATA);
    open();
    catalog_page_note("The Mod stayed as it was: why.");
    frames(2);
    check(times("stayed as it was: why.") == 1, "what the window has to say is drawn on the page");
    start("next", CAT_F_DATA);
    open();
    check(!seen("stayed as it was"), "not on the next mod's page");
}

// With one picture and no links the cursor had no way into the right pane, so what is below its edge was out of reach.
static void the_right_pane_is_in_reach() {
    start("tall", CAT_F_DATA);
    for (int i = 0; i < 5; i++) note_add(MOD_NOTE_WARN, "x");
    height = 420;
    open();
    check(g_right_scrolls, "more than fits");
    press(RIGHT);
    check(g_right, "RIGHT goes into the pane");
    height = 2000;
    open();
    press(RIGHT);
    check(g_right && g_right_item == 0, "nothing to scroll: the picture is there to open large");
}

// The mod's page has no word on who needs the mod: only the questions before it goes.
static void who_needs_it_is_no_line() {
    CatRow *r = start("core", CAT_F_DATA);
    rows[1] = *r;
    snprintf(rows[1].id, sizeof rows[1].id, "user"), snprintf(rows[1].name, sizeof rows[1].name, "The User");
    row_count = 2, rows[1].need_count = 1;
    snprintf(rows[1].needs[0].id, sizeof rows[1].needs[0].id, "core"), rows[1].needs[0].state = CAT_DEP_MET;
    open();
    check(!seen("The User"), "nothing on the needed mod's page");
    catalog_page_open(1), frames(4);
    check(seen("Needs core"), "the one that needs it says so");
}

// A needed mod's line leads to its page, by the pad and the mouse; one that isn't here says so and leads nowhere.
static void a_need_leads_to_its_page() {
    CatRow *r = start("user", CAT_F_DATA);
    r->need_count = 2;
    snprintf(r->needs[0].id, sizeof r->needs[0].id, "core"), snprintf(r->needs[0].name, sizeof r->needs[0].name, "Core"), r->needs[0].state = CAT_DEP_MET;
    snprintf(r->needs[1].id, sizeof r->needs[1].id, "gone"), r->needs[1].state = CAT_DEP_MISSING;
    rows[1] = *r, snprintf(rows[1].id, sizeof rows[1].id, "core"), rows[1].need_count = 0, row_count = 2;
    open();
    check(says("Needs gone") && seen("Not installed"), "one that is missing");
    press(RIGHT), press(DOWN), press(A);
    check(g_row == 1, "A on a line: that mod's page");
    open(), press(RIGHT), press(DOWN), frames(2);
    check(seen("Open"), "the footer says so");
    press(DOWN), frames(2);
    check(g_right_item == 2 && !seen("Open"), "nothing to open for one that isn't here");
    press(A);
    check(g_row == 0, "nor does A");
    open();
    const Drawn *d = find_text("Needs Core");
    click(d ? d->x + 5 : 0, d ? d->y + 5 : 0);
    check(d && g_row == 1, "a click too");
    ImGui::GetIO().AddMousePosEvent(-1000, -1000), frames(2);
    bar_shown = true, presses = 0, open(), press(UP), press(UP), press(UP), press(A);
    check(presses == 1, "and after a click in the pane the keys still reach what is over the page");
    bar_shown = false;
    open(), press(RIGHT), press(DOWN), press(DOWN), press(A);
    check(g_row == 0, "nothing to open for a mod the catalog doesn't have");
}

// The mod's own line about the loaded save, while it is on and unless the health says the same.
static void the_status_line() {
    CatRow *r = start("status", CAT_F_DATA);
    status = "Level 3";
    open();
    check(seen("Level 3"), "on");
    r->on = 0, gen++, frames(3);
    check(!seen("Level 3"), "not while it is off");
    r->on = 1, r->health = CAT_HEALTH_NOTE, snprintf(r->health_why, sizeof r->health_why, "Rules left out: why"), status = r->health_why, gen++, frames(3);
    check(times("Rules left out") == 1, "said once");
}

// The picture leaves the right pane at its edge bit by bit, and the stick takes it there in steps.
static void the_pane_scrolls_gradually() {
    start("tall", CAT_F_DATA);
    for (int i = 0; i < 9; i++) note_add(MOD_NOTE_WARN, "x");
    height = 420;
    open();
    ImGuiWindow *w = window_of("##right");
    check(w && g_right_scrolls && w->Scroll.y == 0, "at its top");
    const float hero = g_rows_prev.front().bot - g_rows_prev.front().top;
    const auto cut_at_pane = [&]() {   // the picture's own drawing is cut by nothing but the pane
        for (const ImDrawCmd &c : w->DrawList->CmdBuffer)
            if (c.ElemCount && c.ClipRect.y > w->InnerClipRect.Min.y + 1 && c.ClipRect.w - c.ClipRect.y > hero * 0.3f) return false;
        return true;
    };
    stick(ImGuiKey_GamepadRStickDown, 1, 1);
    const float first = w->Scroll.y;
    check(first > 0 && first < hero * 0.5f, "a push starts it moving");
    frames(60);
    const float one = w->Scroll.y;
    check(one > first && one < hero - 20 && cut_at_pane(), "one step leaves part of the big picture in view");
    stick(ImGuiKey_GamepadRStickUp, 1, 1), frames(60);
    check(w->Scroll.y == 0, "and one back is the top");
    stick(ImGuiKey_GamepadRStickDown, 1, 200), frames(30);
    check(w->Scroll.y >= w->ScrollMax.y - 1, "held: to the end");
    stick(ImGuiKey_GamepadRStickUp, 1, 200), frames(30);
    check(w->Scroll.y == 0, "and back");
    for (int i = 0; i < 12; i++) stick(ImGuiKey_GamepadRStickDown, 1, 1), frames(30);
    check(w->Scroll.y >= w->ScrollMax.y - 1, "step by step too");
    height = 2000;
}

// The state in the bar is never cut: where it has no room it takes a second row, in every language.
static void a_long_state_takes_two_rows() {
    for (const char *l : {"en", "ru", "zh-Hans"}) {
        lang = l;
        for (int on = 0; on < 2; on++) {
            CatRow *r = start("waits", CAT_F_DATA | CAT_F_REMOVABLE | CAT_F_PENDING);
            r->on = on, r->applies = CAT_APPLIES_RESTART;
            const char *state = menu_text(on ? UI_CAT_P_ON_NEXT_START : UI_CAT_P_OFF_NEXT_START);
            width = 1280;
            open();
            check(seen(state), "with room, one row");
            for (int w : {900, 480, 400}) {
                width = w;
                frames(3);
                check(says(state), "narrower, the whole state still shows");
                check(y_of(menu_text(UI_CAT_P_UNDO)) + 12 < y_of(menu_text(UI_CAT_P_TAB_OVERVIEW)), "what X does stays inside the bar");
            }
        }
    }
    lang = "en", width = 1280;
}

// Performance only where the card has a measurement.
static void performance_only_when_measured() {
    CatRow *r = start("cost", CAT_F_DATA | CAT_F_REMOVABLE);
    open();
    check(seen(menu_text(UI_CAT_PAGE_COMPAT)) && !seen(menu_text(UI_CAT_P_PERFORMANCE)) && !seen("Frame cost"), "not measured: no section");
    snprintf(r->perf_deck, sizeof r->perf_deck, "little there"), gen++;
    open();
    check(seen(menu_text(UI_CAT_P_PERFORMANCE)) && seen("little there"), "on a Deck only: its line");
    snprintf(r->perf, sizeof r->perf, "little here"), gen++;
    open();
    check(seen("little here") && y_of("little here") < y_of("little there"), "both, the PC's first");
}

// The Versions tab: the version that is here, and whether it is the one in use.
static void the_version_that_is_here() {
    CatRow *r = start("versions", CAT_F_DATA | CAT_F_REMOVABLE);
    r->applies = CAT_APPLIES_RESTART, snprintf(r->version, sizeof r->version, "2.1");
    open();
    g_tab = TAB_CHANGELOG, frames(3);
    check(seen("Versions") && seen("Active"), "on: in use");
    r->flags |= CAT_F_PENDING, gen++, frames(3);
    check(!seen("Active") && seen("Installed"), "turned on just now: not before the next start");
    r->on = 0, gen++, frames(3);
    check(seen("Active"), "turned off just now: until the next start");
    r->flags &= ~(unsigned)CAT_F_PENDING, gen++, frames(3);
    check(!seen("Active") && seen("Installed"), "off");
    r->applies = CAT_APPLIES_LOAD, r->on = 1, r->flags |= CAT_F_PENDING, gen++, frames(3);
    check(!seen("Active") && seen("Installed"), "turned on, from the next load: not yet");
    r->on = 0, gen++, frames(3);
    check(seen("Active"), "turned off, from the next load: until then");
    r->version[0] = 0, gen++, frames(3);
    check(times("The Mod") >= 2 && !seen("v2.1"), "it names no version: its name");
}

// The changelog: a version's lines are indented under its heading, the version that is here is marked, and a change is news until it is read.
static void a_changelog_by_version() {
    CatRow *r = start("log", CAT_F_DATA | CAT_F_BUILTIN);
    snprintf(r->version, sizeof r->version, "1");
    changelog = "## 1\n\n- The first\n";
    open();
    g_tab = TAB_CHANGELOG;
    frames(3);
    changelog = "## 1.1\n\nNewer\n\n### Fixed\n\n- a thing\n\n## 1.0.0\n\n- Initial release\n", gen++;
    snprintf(r->version, sizeof r->version, "1.0.0");
    g_tab = TAB_OVERVIEW;
    frames(3);
    check(catalog_readme_dot(), "it changed: news");
    g_tab = TAB_CHANGELOG;
    frames(3);
    check(seen("v1.1") && seen("v1.0.0") && seen("Initial release"), "each version's heading reads the same way");
    check(!catalog_readme_dot(), "read: no news");
    check(g_docs.installed_head == 4 && times("Active") == 1 && !seen("On this PC"), "the installed one is marked");
    r->applies = CAT_APPLIES_RESTART;
    const auto pill = [&](int on, unsigned pending, const char *says, const char *what) {
        r->on = on, r->flags = (r->flags & ~(unsigned)CAT_F_PENDING) | pending, gen++;
        frames(3);
        check(times(says) == 1 && times("Active") + times("Installed") == 1, what);
    };
    pill(0, 0, "Installed", "off: not called active");
    pill(1, CAT_F_PENDING, "Installed", "on from the next start: not yet");
    pill(0, CAT_F_PENDING, "Active", "off from the next start: still in use");
    pill(1, 0, "Active", "and as before");
    float head = -1, line = -1, small = -1, item = -1;
    for (const Piece &p : g_lay_changelog.pieces) {
        const std::string t(g_changelog.text + p.at, p.len);
        if (t == "v1.1") head = p.x;
        if (t == "Newer") line = p.x;
        if (t == "Fixed") small = p.x;
        if (t.find("Initial") == 0) item = p.x;
    }
    check(head == 0 && line > head && small == line && item > line, "its lines stand under it, indented");
    snprintf(r->version, sizeof r->version, "2"), changelog += "\n", gen++;
    g_tab = TAB_OVERVIEW;
    frames(3);
    check(catalog_readme_dot(), "a later version is news");
}

// The menu language's own changelog reads as the English one does: versions, the installed mark, the indent.
static void a_changelog_in_the_menu_language() {
    lang = "zh-Hans";
    CatRow *r = start("translated", CAT_F_DATA | CAT_F_BUILTIN);
    snprintf(r->version, sizeof r->version, "1.0.0");
    changelog = "## 1.0.0\n\n- Initial release\n", changelog_zh = "## 1.1\n\n- Later\n\n## 1.0.0\n\n- Translated\n";
    open();
    g_tab = TAB_CHANGELOG;
    frames(3);
    check(seen("v1.0.0") && seen("Translated") && !seen("Initial release"), "the menu language's file");
    check(g_docs.installed_head == 2 && seen(menu_text(UI_CAT_P_ACTIVE_PILL)), "its installed version is marked");
    float head = -1, item = -1;
    for (const Piece &p : g_lay_changelog.pieces) {
        const std::string t(g_changelog.text + p.at, p.len);
        if (t == "v1.0.0") head = p.x;
        if (t == "Translated") item = p.x;
    }
    check(head == 0 && item > px(22, 1) * 0.5f, "its lines are indented");
    lang = "en";
}

// What was read is the mod's changelog, not one language of it: another menu language is no news, a change is, in each.
static void a_language_change_is_no_news() {
    start("speaks", CAT_F_DATA);
    changelog = "## 1.0.0\n\n- Initial release\n", changelog_zh = "## 1.0.0\n\n- Translated\n";
    open();
    g_tab = TAB_CHANGELOG;
    frames(3);
    check(seen("Initial release") && !catalog_readme_dot(), "read in English");
    g_tab = TAB_OVERVIEW, lang = "zh-Hans", gen++;
    frames(3);
    check(!catalog_readme_dot(), "nothing new in another language");
    changelog = "## 1.1\n\n- Later\n\n## 1.0.0\n\n- Initial release\n", gen++;
    frames(3);
    check(catalog_readme_dot(), "a new version is news in that language too");
    g_tab = TAB_CHANGELOG;
    frames(3);
    check(seen("Translated") && !catalog_readme_dot(), "read there");
    g_tab = TAB_OVERVIEW, lang = "en", gen++;
    frames(3);
    check(!catalog_readme_dot(), "and so read in English");
    changelog.clear(), changelog_zh = "## 1\n\n- One\n", lang = "zh-Hans", gen++;
    frames(3);
    check(catalog_readme_dot(), "only a translated file: that one counts");
    lang = "en";
}

// The Versions tab with a changelog that doesn't name the version that is here, or none.
static void versions_without_a_named_one() {
    CatRow *r = start("unnamed", CAT_F_DATA);
    snprintf(r->version, sizeof r->version, "1.4");
    changelog = "# Changes\n\nNo version is named here.\n";
    open();
    g_tab = TAB_CHANGELOG, frames(3);
    check(seen("v1.4") && seen("Active") && seen("No version is named here."), "the version that is here stands over the changelog");
    changelog.clear(), gen++, frames(3);
    check(seen("v1.4") && seen("This mod has no changelog."), "none: said");
    r->flags |= CAT_F_AVAILABLE, changelog = "## 1.4\n\n- x\n", gen++, frames(3);
    check(seen("Its changelog comes with it once it is installed.") && times("Active") == 0, "a mod that isn't here has no folder to read");
}

// The files are read again when one of them changed, also by hand while the page is open, and not each time the rows are built.
static void files_read_when_they_change() {
    start("edited", CAT_F_DATA);
    readme = "# One\n\nFirst.\n";
    open();
    const int before = opened;
    for (int i = 0; i < 5; i++) gen++, frames(3);
    check(opened == before && seen("First."), "the rows built again, the files as they were: nothing is read");
    readme = "# One\n\nSecond, by hand.\n", gen++, frames(3);
    check(seen("Second,") && !seen("First."), "an edit shows with the next rows");
    readme[7] = 'T', file_time++, gen++, frames(3);
    check(seen("Tecond,"), "one of the same length too");
    const int read = opened;
    changelog = "## 1\n\n- x\n", gen++, frames(3);
    check(opened > read, "a changelog that came");
    readme.clear(), gen++, frames(3);
    check(!seen("Tecond,"), "a README that went");
}

// UP / DOWN go from section to section of a long README, and the footer says so.
static void sections_of_a_readme() {
    start("long-readme", CAT_F_DATA);
    for (int i = 0; i < 6; i++) readme += "## Part " + std::to_string(i) + "\n\nline\n\nline\n\nline\n\nline\n\nline\n\nline\n\nline\n\n";
    height = 600;
    open();
    check(seen("Sections"), "the hint");
    float at[4] = {body_y()};
    for (int i = 1; i < 4; i++) press(DOWN), frames(60), at[i] = body_y();
    check(at[1] > at[0] && at[2] > at[1] && at[3] > at[2], "DOWN: the next ones");
    check(fabsf((at[3] - at[2]) - (at[2] - at[1])) <= 2, "a section each");
    press(UP), frames(60);
    check(fabsf(body_y() - at[2]) <= 1, "UP: back to the one before");
    check(g_scroll_to < 0, "it arrived");
    const Drawn *part = find_text("line");
    ImGui::GetIO().AddMousePosEvent(part->x + 5, part->y + 5), frames(2);
    ImGui::GetIO().AddMouseWheelEvent(0, -1), frames(60);
    check(body_y() > at[2] + 20, "the wheel scrolls on from there");
    ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX), frames(2);
    for (int i = 0; i < 8 && g_at == AT_BODY; i++) press(UP), frames(60);
    check(g_at == AT_TABS, "from the top to the tabs");
    readme = "# Short\n\nline\n", gen++, open();
    check(!seen("Sections"), "a short one has nothing to jump to");
    height = 2000;
}

// The Overview's works-with cards open the partner's page; the right pane no longer lists them, nor where the mod is kept.
static void works_with_cards() {
    CatRow *r = start("the-mod", CAT_F_DATA);
    readme = "# The Mod\n\nText.\n\n## Works with\n\n<!-- works-with: core -->\nIt does more with it.\n\n<!-- works-with: lamp -->\nAnd with this.\n";
    for (int i = 1; i < 3; i++) {
        rows[i] = *r;
        snprintf(rows[i].id, sizeof rows[i].id, "%s", i == 1 ? "core" : "lamp"), snprintf(rows[i].name, sizeof rows[i].name, "%s", i == 1 ? "Core" : "Lamp");
    }
    row_count = 3;
    open();
    check(times("Core") == 2 && !seen("Works with Core") && !seen("Kept in"), "once (its bold name is two draws), in the Overview");
    check(g_stops.size() == 2, "two cards to stop at");
    press(DOWN), press(A);
    check(g_row == 1, "the pad: the first one's page");
    open(), press(ImGuiKey_DownArrow), press(ImGuiKey_DownArrow), press(ImGuiKey_Enter);
    check(g_row == 2, "the keyboard: the second's");
    open();
    for (const Drawn &d : drawn)
        if (d.text == "Core") ImGui::GetIO().AddMousePosEvent(d.x + 5, d.y + 5);
    frames(2), ImGui::GetIO().AddMouseButtonEvent(0, true), frames(2), ImGui::GetIO().AddMouseButtonEvent(0, false), frames(3);
    check(g_row == 1, "the mouse");
    ImGui::GetIO().AddMousePosEvent(-1000, -1000), frames(2);
    row_count = 1, gen++, open();
    check(g_stops.empty(), "a mod the catalog doesn't have is no link");
}

// The changelog's works-with card opens its own mod, not the one the README has at the same block; the wheel and Page Down let go of a card.
static void works_with_in_the_changelog() {
    CatRow *r = start("the-mod", CAT_F_DATA);
    std::string rest;
    for (int i = 0; i < 80; i++) rest += "\n\nline";
    readme = "## Works with\n\n<!-- works-with: core -->\nMore.\n" + rest, changelog = "## 1.0.0\n\n<!-- works-with: lamp -->\nMore.\n";
    for (int i = 1; i < 3; i++) {
        rows[i] = *r;
        snprintf(rows[i].id, sizeof rows[i].id, "%s", i == 1 ? "core" : "lamp"), snprintf(rows[i].name, sizeof rows[i].name, "%s", i == 1 ? "Core" : "Lamp");
    }
    row_count = 3;
    open();
    press(DOWN);
    check(g_stop >= 0, "the card");
    press(ImGuiKey_PageDown), frames(30);
    check(g_stop == STOP_NONE, "Page Down leaves it");
    press(A);
    check(g_row == 0, "A opens nothing that is out of sight");
    open(), tab_to(r, TAB_CHANGELOG), frames(4);
    check(g_stops.size() == 1, "the changelog's card is a stop");
    press(DOWN), press(DOWN), press(A);
    check(g_row == 2, "A: the changelog's mod");
}

// A table wider than the page: a short column keeps its words whole beside a long one, every cell inside its own column.
static void wide_tables() {
    start("tables", CAT_F_DATA);
    std::string words, word(60000, 'w');
    for (int i = 0; i < 80; i++) words += "words ";
    readme = "| Setting | What it does |\n|---|---|\n| Opacity | " + words + "|\n\n| Other | Table |\n|---|---|\n| a | b |\n";
    open();
    check(seen("Setting") && seen("Opacity") && seen("What it does"), "whole words");
    const Drawn *a = find_text("Setting"), *b = find_text("Opacity"), *c = find_text("What it does"), *o = find_text("Other"), *t = find_text("Table");
    check(a && b && c && a->x == b->x && c->x > a->x + 60, "in columns");
    check(o && t && c && t->x > c->x + 60, "the next table has columns of its own");
    for (const char *label : {"Transparency", "Transparencies", "Arc transparency", "Extraordinary label", "WWWWWWWWWWWW", "iiiiiiiiiiiiiiiiiiiiiiii"})
        for (const std::string &other : {std::string("Short"), words}) {   // a table with room, and one without
            readme = "| Setting | What it does |\n|---|---|\n| " + std::string(label) + " | " + other + "|\n", gen++, open();
            check(seen(label), label);
        }
    readme = "| a | b |\n|---|---|\n| " + word + " | \xc3\xa9 |\n", gen++, open();
    check(!seen("Active") && seen("\xc3\xa9"), "a word as long as a file: broken, and nothing else shows");
}

// A README cut at its limit whose only section is the turn-off one is drawn in two parts: the line about the rest is the last one's.
static void a_long_readme_in_two_parts() {
    start("long", CAT_F_DATA);
    readme = "Text.\n\n## Turning it off\n\n<!-- turn-off -->\nIt stops.\n";
    while (readme.size() < 300000) readme += "\nline line line line line line line line line line line line line\n";
    open();
    check(seen("Text.") && !seen("The rest of this file"), "not in the middle of the page");
}

// A button of the window stands over the page: only UP past the tabs and the action bar goes there, and a key that is the page's
// never presses it too.
static void a_button_over_the_page() {
    start("under", CAT_F_DATA | CAT_F_REMOVABLE);
    bar_shown = true, presses = toggles = 0;
    open();
    press(A), press(DOWN), press(A);
    check(!presses, "A on the page");
    open();
    press(UP);
    check(g_at == AT_TABS && !presses, "UP from the top: the tabs");
    press(UP);
    check(g_at == AT_BAR, "then the action bar");
    press(UP), press(A);
    check(presses == 1 && !toggles, "then what is over the page, and A is its");
    press(RIGHT), press(A);
    check(presses == 2 && !toggles, "RIGHT there stays there");
    press(DOWN), press(A);
    check(presses == 2 && toggles == 1 && g_at == AT_BAR, "DOWN comes back to the action bar");
    press(UP), open(), press(A);
    check(presses == 2, "another page starts on the page");
    hold(UP, 90);
    check(g_at == AT_TABS, "a held UP stops at the tabs");
    press(UP), press(UP);
    bar_shown = false, frames(3);   // the button goes, and Dear ImGui's cursor stays on nothing
    press(DOWN), press(DOWN), press(RIGHT);
    check(g_right, "the page's keys are its own again at once");
}

static void a_box_over_the_page() {
    start("under", CAT_F_DATA | CAT_F_REMOVABLE);
    bar_shown = true, presses = box_yes = 0;
    open(), press(DOWN);
    check(!GImGui->NavCursorVisible, "the page's keys are its own");
    box_asked = true, frames(4);
    press(A);
    check(box_yes == 1 && !seen("Box yes"), "a box over a mod's page: its first answer is there for the first A");
    press(A), press(DOWN), press(A);
    check(box_yes == 1 && !presses, "after the box A is the page's again, not the bar's over it");
    press(UP), press(UP), press(UP);
    box_asked = true, frames(4), press(A);
    check(box_yes == 2, "with the cursor on the bar too");
    press(A);
    check(presses == 1, "and there it is again after the box");
    bar_shown = false;
}

// The tabs and the action bar take the cursor: every piece by the pad and by the keyboard.
static void the_cursor_goes_everywhere() {
    for (int keys = 0; keys < 2; keys++) {
        const ImGuiKey up = keys ? ImGuiKey_UpArrow : UP, down = keys ? ImGuiKey_DownArrow : DOWN, left = keys ? ImGuiKey_LeftArrow : LEFT,
                       right = keys ? ImGuiKey_RightArrow : RIGHT, a = keys ? ImGuiKey_Enter : A;
        start("walk", CAT_F_DATA | CAT_F_REMOVABLE);
        toggles = 0;
        open(), press(up);
        check(g_at == AT_TABS && seen("Tabs"), "UP from the top of a document");
        press(left);
        check(g_tab == TAB_OVERVIEW, "it stops at the first tab");
        press(right);
        check(g_tab == TAB_CHANGELOG && g_at == AT_TABS && !GImGui->NavCursorVisible, "RIGHT changes the tab at once and stays on them");
        press(right), press(right), press(right);
        check(g_tab == PAGE_TABS - 1 && g_at == AT_TABS, "and at the last");
        press(down);
        check(g_at == AT_BODY, "DOWN: into it");
        press(up), press(up);
        check(g_at == AT_BAR, "the action bar");
        press(a);
        check(toggles == 1, "its switch");
        press(down);
        check(g_at == AT_TABS, "DOWN: the tabs");
        press(ImGuiKey_GamepadR2);
        check(g_at == AT_TABS, "the triggers change them there too");
    }
}

// The left stick scrolls a document, the right one is the right pane's: pictures and scroll, on every tab; R3 the picture large.
static void the_sticks() {
    CatRow *r = start("sticks", CAT_F_DATA);
    r->shot_count = 3;
    for (int i = 0; i < 3; i++) snprintf(r->shots[i], sizeof r->shots[i], "%d.jpg", i), pictures[r->shots[i]] = 1000;
    std::string names, groups;
    for (int i = 0; i < CAT_CREDIT_NAMES; i++) names += (i ? ", \"Name " : "\"Name ") + std::to_string(i) + "\"";
    for (int i = 0; i < CAT_CREDIT_GROUPS; i++) groups += (i ? ", {\"group\": \"Group " : "{\"group\": \"Group ") + std::to_string(i) + "\", \"names\": [" + names + "]}";
    card = "{\"credits\": [" + groups + "]}";   // more than the tab holds
    height = 420;
    open(), g_tab = TAB_CREDITS, frames(3);
    left_stick_y = -0.5f, frames(8);
    const float half = body_y();
    left_stick_y = -1, frames(8);
    check(half > 50 && body_y() - half > half * 1.5f, "the left stick scrolls the text by how far it is pushed");
    left_stick_dir = 1, left_stick_y = 0, frames(2);
    const float was = body_y();
    press(DOWN);
    check(body_y() == was && g_scroll_to < 0, "its D-pad direction jumps nowhere");
    left_stick_dir = 0, press(DOWN), frames(60);
    check(body_y() > was, "the D-pad's own does");
    const int slots = gallery_slots(r);
    g_shot = 0, stick(ImGuiKey_GamepadRStickRight, stick_at(0.48f), 10);
    check(g_shot == 0, "the right stick pushed less than half: nothing");
    stick(ImGuiKey_GamepadRStickRight, stick_at(0.52f), 10);
    check(g_shot == 1, "half: a picture");
    g_shot = 0, stick(ImGuiKey_GamepadRStickRight, 1, 10);
    check(g_shot == 1 && !g_right, "the right stick: one picture a push, from the text");
    stick(ImGuiKey_GamepadRStickRight, 1, 75);
    check(g_shot > 1 && g_shot <= 3 && g_shot < slots, "held, slowly on");
    stick(ImGuiKey_GamepadRStickRight, 1, 300);
    check(g_shot == slots - 1, "to the last one");
    g_tab = TAB_CHANGELOG, frames(3), stick(ImGuiKey_GamepadRStickLeft, 1, 10);
    check(g_shot == slots - 2 && seen("Pictures") && seen("Enlarge"), "on the Versions tab too, and the footer says so");
    press(ImGuiKey_GamepadR3);
    check(popup_open(), "R3: large");
    const int at = g_shot;
    stick(ImGuiKey_GamepadRStickLeft, 1, 10);
    check(g_shot == at - 1, "the right stick steps there too");
    press(ImGuiKey_GamepadR3);
    check(!popup_open(), "R3 closes it");
    ImGui::GetIO().AddKeyEvent(ImGuiKey_GamepadL3, true), press(ImGuiKey_GamepadR3), ImGui::GetIO().AddKeyEvent(ImGuiKey_GamepadL3, false), frames(3);
    check(!popup_open(), "both sticks pressed is not it");
    g_tab = TAB_OVERVIEW, frames(3), press(ImGuiKey_RightArrow), press(ImGuiKey_Enter);
    check(popup_open(), "Enter on the picture: large, by the keyboard");
    press(ImGuiKey_Escape);
    check(!popup_open() && g_right && g_right_item == 0, "Esc closes it, and the cursor is on the picture again");
    press(A);
    check(popup_open(), "A: large again");
    press(ImGuiKey_GamepadFaceRight);
    check(!popup_open() && g_right && g_right_item == 0, "so does B");
    press(ImGuiKey_GamepadFaceRight);
    check(!g_right, "B once more leaves the pane");
    press(RIGHT), press(ImGuiKey_Enter);
    press(ImGuiKey_Escape);
    check(!popup_open() && g_row >= 0, "Esc closes it");
    height = 2000;
}

static CatRow *tutorial_mod(int on) {
    CatRow *r = start("teach", CAT_F_DATA | CAT_F_BUILTIN | CAT_F_TUTORIAL);
    r->on = on;
    tut_title = "How to teach", tut_text = {"The first page.\nIts second line.", "Press \001 or [ST:icon p1=pls ] to go[XX:gone ] on.", "The last page."};
    tut_picture = {"tutorial/1.jpg", "tutorial/2.jpg", ""};
    pictures = {{"tutorial/1.jpg", 1000}, {"tutorial/2.jpg", 1000}}, ahead.clear(), bad_picture.clear();
    open();
    return r;
}
static bool box_open() { return popup_open() && seen("How to teach"); }

static void show_me_how() {
    height = 800, ImGui::GetIO().DisplaySize = ImVec2(1280, 800);
    for (int on : {0, 1}) {
        tutorial_mod(on);
        const int reads = tut_reads;
        check(seen("Show me how") && !popup_open(), on ? "on: the key" : "off: the key");
        press(Y);
        check(box_open() && says("The first page. Its second line.") && in_view("second") && seen("1 of 3"), on ? "on: Y opens it on the first page" : "off: Y opens it on the first page");
        check(y_of("second") > y_of("first") + 5, "the author's own lines");
        check(asked.count("tutorial/1.jpg") && ahead.count("tutorial/2.jpg") && !seen("No picture"), "its picture, and the next one ahead of time");
        press(LEFT);
        check(box_open() && seen("1 of 3"), "nothing is before the first");
        press(RIGHT);
        check(seen("2 of 3") && !seen("first") && seen("Press") && !seen("[ST") && !seen("[XX") && !seen("gone"), "RIGHT turns the page; no tag of the game's is left in the text");
        check(times("A") >= 1 && find_text("+") && find_text("+")->text == "+", "the buttons are marks in the line");
        check(glyph_source == GLYPH_SOURCE_PAD, "a pad's");
        press(ImGuiKey_GamepadR1);
        check(seen("3 of 3") && says("The last page.") && seen("No picture"), "RB too; a page without a picture says so");
        press(RIGHT), press(ImGuiKey_GamepadR1);
        check(box_open() && seen("3 of 3"), "nothing is after the last");
        press(ImGuiKey_GamepadL1);
        check(seen("2 of 3"), "LB: back");
        frames(30);
        check(sheets_asked, "the button pictures were asked for");
        check(tut_reads == reads + 1, "the folder is read once, not while it is drawn");
        press(ImGuiKey_GamepadFaceRight);
        check(!popup_open() && g_row >= 0 && g_tab == TAB_OVERVIEW, "B closes it, and only it");
        asked.clear(), ahead.clear(), frames(5);
        check(!asked.count("tutorial/2.jpg") && ahead.empty(), "its pictures are no longer asked for");
        press(Y);
        check(box_open() && seen("1 of 3"), "again: from the first page");
        press(A), press(A);
        check(seen("3 of 3"), "A goes on");
        press(A);
        check(!popup_open(), "and closes after the last");
    }

    // the keyboard and the mouse
    press(ImGuiKey_H);
    check(box_open(), "H opens it");
    press(ImGuiKey_RightArrow), press(ImGuiKey_E);
    check(seen("3 of 3"), "the arrow keys and E");
    press(ImGuiKey_LeftArrow), press(ImGuiKey_Q);
    check(seen("1 of 3"), "and back");
    const Drawn *count = find_text("1 of 3");
    click(640 + 200, count ? count->y + 200 : 0);
    check(seen("2 of 3"), "a click on the picture's right side: on");
    click(640 - 200, 300);
    check(seen("1 of 3"), "on its left: back");
    click(640 - 200, 300);
    check(box_open() && seen("1 of 3"), "nothing there on the first page");
    click(5, 5);
    check(!popup_open() && g_row >= 0, "a click outside closes it");
    press(ImGuiKey_H), press(ImGuiKey_Escape);
    check(!popup_open() && g_row >= 0, "Esc closes it");
    g_tab = TAB_CREDITS, frames(3), press(Y);
    check(box_open(), "Y, from another tab");
    press(ImGuiKey_GamepadFaceRight);
    check(!popup_open() && g_tab == TAB_CREDITS, "and back to it");

    // what a folder can get wrong
    tutorial_mod(0);
    pictures.erase("tutorial/1.jpg"), press(Y);
    check(box_open() && seen("No picture") && says("The first page."), "a missing picture: its text still shows");
    press(ImGuiKey_GamepadFaceRight);
    tutorial_mod(0), bad_picture = "tutorial/1.jpg", press(Y);
    check(box_open() && seen("No picture"), "one that can't be read");
    press(ImGuiKey_GamepadFaceRight);
    tutorial_mod(0), tut_title.clear(), tut_text[0] = std::string(2000, 'w') + "\n[ST:icon p1=", press(Y);
    check(popup_open() && seen("The Mod") && seen("1 of 3") && in_view("Close"), "no title: the mod's name; a text far too long leaves the rest where it is");
    press(ImGuiKey_GamepadFaceRight);
    tutorial_mod(0), tut_text.clear(), press(Y);
    check(!popup_open() && says("Its tutorial can't be read"), "no page at all: a line says so");
    CatRow *r = tutorial_mod(0);
    r->flags &= ~(unsigned)CAT_F_TUTORIAL, gen++, frames(3);
    check(!seen("Show me how"), "a mod without a tutorial: no word of it");
    press(ImGuiKey_H);
    check(!popup_open(), "and no key");
    height = 2000, ImGui::GetIO().DisplaySize = ImVec2(1280, 2000);
    ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
}

static void text_of_one_language() {
    start("mod", 0);
    one_language = 0, asked_folders = 0;
    open();
    check(!seen("only Japanese") && asked_folders == 1, "a mod without text: no word of a language, its folder read once");
    one_language = 2, card = "{}", gen++;
    frames(9);
    check(seen("only Japanese") && asked_folders == 2, "text of another language than the game's: said, and read once more as its mod.json changes");
    start("other", CAT_F_AVAILABLE);
    open();
    check(!seen("only Japanese") && asked_folders == 2, "a mod that isn't here has no folder to read");
    one_language = 0;
}

static void footer_keeps_back() {
    CatRow *r = start("long", CAT_F_DATA);
    snprintf(r->author, sizeof r->author, "An Author With Quite A Long Name Indeed");
    rows[1] = *r, snprintf(rows[1].id, sizeof rows[1].id, "second"), row_count = 2;
    width = 1280;
    open();
    check(seen("Back") && seen("More by An Author"), "room for all: every hint shows");
    int all = 0, before = 0;
    for (width = 1280; width >= 120; width -= 40) {
        frames(2);
        const Drawn *back = NULL, *first = NULL;
        int n = 0;
        for (const Drawn &d : drawn)
            if (d.y > height - 40) {
                if (d.text == "Back") back = &d;
                if (d.text == "Tabs" || d.text == menu_text(UI_CAT_P_HINT_TABS)) first = &d;
                n++;
            }
        check(back && back->x + ImGui::CalcTextSize("Back").x <= width, "Back is always inside the window");
        if (!all) all = before = n;
        check(n <= before, "narrower never shows more");
        if (n < all && n > 4) check(!seen("More by An Author"), "the long, least needed one goes first");
        if (n > 4) check(first != NULL, "the first ones stay longest");
        before = n;
    }
    check(before < all, "some gave way");
    width = 1280;
}

int main(void) {
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1280, 2000), io.DeltaTime = 1.0f / 60, io.IniFilename = NULL;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    io.Fonts->Build();
    a_tag_lasts_the_visit();
    pictures_past_a_limit();
    author_notes();
    nothing_is_said_of_what_is_missing();
    credits_and_links();
    chips_say_where_it_is_from();
    the_switch_has_its_line();
    a_refusal_is_a_line();
    the_right_pane_is_in_reach();
    who_needs_it_is_no_line();
    a_need_leads_to_its_page();
    the_status_line();
    the_pane_scrolls_gradually();
    a_long_state_takes_two_rows();
    performance_only_when_measured();
    the_version_that_is_here();
    a_changelog_by_version();
    a_changelog_in_the_menu_language();
    a_language_change_is_no_news();
    versions_without_a_named_one();
    files_read_when_they_change();
    sections_of_a_readme();
    works_with_cards();
    works_with_in_the_changelog();
    wide_tables();
    a_long_readme_in_two_parts();
    a_button_over_the_page();
    a_box_over_the_page();
    the_cursor_goes_everywhere();
    the_sticks();
    show_me_how();
    text_of_one_language();
    footer_keeps_back();
    ImGui::DestroyContext();
    if (!failures) printf("ok %d\n", checks);
    else printf("%d of %d checks failed\n", failures, checks);
    return failures;
}
