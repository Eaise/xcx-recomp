// The mod catalog's window (runtime/ui/catalog_window.cpp, catalog_kit.cpp) drawn headless by ImGui on made-up rows and
// driven with a pad's buttons, the mouse and keys, for tests/mod_catalog_grid_test.py. What is on screen is read from the
// texts ImGui draws (the test builds imgui_draw.cpp with a call of ui_spy in ImDrawList::AddText). Prints "ok <n>" or a
// "FAIL <check>" per failure.
#include "../runtime/ui/catalog_window.cpp"
#include "../runtime/ui/menu_nav.h"

#include <map>
#include <string>
#include <vector>

// ---- what ImGui drew in the last frame
struct Drawn { std::string text; float x, y; };
static std::vector<Drawn> drawn;
extern "C" void ui_spy(const char *b, const char *e, float x, float y) {
    drawn.push_back({e ? std::string(b, e) : std::string(b), x, y});
}
static const Drawn *find_text(const char *t) {
    for (const Drawn &d : drawn)
        if (d.text.find(t) != std::string::npos) return &d;
    return NULL;
}
static bool seen(const char *t) { return find_text(t) != NULL; }
static int words(const char *t) {   // the texts that are this and nothing more
    int n = 0;
    for (const Drawn &d : drawn) n += d.text == t;
    return n;
}
static int times(const char *t) {
    int n = 0;
    for (const Drawn &d : drawn) n += d.text.find(t) != std::string::npos;
    return n;
}

// ---- F1 > Game's rows: only its notices
static std::string moved_rows, moved_press, moved_focus;
void opt_focus_key(const char *key) { moved_focus = key; }
bool opt_moved(const char *id, const char *name, const char *where, const char *desc) {
    moved_rows += std::string(name) + ": " + where + "\n";
    if (!strstr(desc, name)) moved_rows += "(its text doesn't name it)\n";
    return moved_press == id ? moved_press.clear(), true : false;
}

// ---- the rows and the rest of the game, made up
static CatRow rows[24];
static CatSetting sets[2];
static int row_count, set_count, set_on_calls, installs_asked, seen_calls, missing_ours;
static uint64_t gen = 1;
static std::string refuse_id;          // turning this mod is refused, for the library's reason (none known: 0), read once
static int refuse_why, refusal;
static const char *clashes[2];         // turning anything on turns these off, asked first
static int room;                       // so many mods at most are on, 0: no limit
static std::string calls;              // what was switched, in order: +id, -id
static const char *needs_too;          // turning anything off turns this mod off too, asked first
static std::string entry_text;         // what the menu's text entry answers with
static int entry_answer, entries;
extern "C" {
void cat_refresh(void) {}
void cat_source_install(void) { installs_asked++; }
void cat_showing(void) {}
uint64_t cat_generation(void) { return gen; }
int cat_count(void) { return row_count; }
const CatRow *cat_row(int i) { return i >= 0 && i < row_count ? &rows[i] : NULL; }
int cat_find(const char *id) {
    for (int i = 0; i < row_count; i++)
        if (!strcmp(rows[i].id, id)) return i;
    return -1;
}
int cat_setting_count(void) { return set_count; }
const CatSetting *cat_setting(int i) { return i >= 0 && i < set_count ? &sets[i] : NULL; }
int cat_picture_path(int, const char *, char *, size_t) { return 0; }
const char *cat_source_name(int s) { return s == CAT_SRC_NEXUS ? "Nexus Mods" : s == CAT_SRC_GAMEBANANA ? "GameBanana" : s == CAT_SRC_BUILTIN ? "Included" : "Imported"; }
int cat_plan_toggle(int row, int on, CatPlan *p) {   // everything it needs that is off
    memset(p, 0, sizeof *p);
    if (!on) {
        if (needs_too) p->turn_off[p->turn_off_count++] = cat_find(needs_too);
        return p->turn_off_count;
    }
    const CatRow *r = &rows[row];
    for (int i = 0; i < r->need_count; i++) {
        const int k = cat_find(r->needs[i].id);
        if (k < 0) snprintf(p->blocked, sizeof p->blocked, "Needs %s: not installed", r->needs[i].id);
        else if (!rows[k].on) p->turn_on[p->turn_on_count++] = k;
    }
    for (const char *c : clashes)
        if (c) p->turn_off[p->turn_off_count++] = cat_find(c);
    return p->blocked[0] || p->turn_on_count || p->turn_off_count;
}
int modlib_refusal(void) {
    const int why = refusal;
    refusal = 0;
    return why;
}
int cat_set_on(int row, int on) {
    set_on_calls++;
    if (refuse_id == rows[row].id) {
        if (refuse_why) refusal = refuse_why;
        return -1;
    }
    int ons = 0;
    for (int i = 0; i < row_count; i++) ons += rows[i].on;
    if (on && room && ons >= room) return refusal = MODLIB_WHY_LUA_LIMIT, -1;
    calls += (on ? " +" : " -") + std::string(rows[row].id);
    for (int i = 0; !on && i < set_count; i++)
        if (sets[i].row == row) snprintf(sets[i].stored, sizeof sets[i].stored, "b:0");
    rows[row].on = on, gen++;
    return 0;
}
int cat_set_on_part(int s, int on) {
    calls += (on ? " +" : " -") + std::string(sets[s].key);
    snprintf(sets[s].stored, sizeof sets[s].stored, "b:%d", on);
    return rows[sets[s].row].on = on, gen++, 0;
}
int cat_plan_switch(const CatPlan *p, int i, int on) { return cat_set_on(p->turn_on[i], on); }
void cat_plan_name(int row, int, char *out, size_t cap) { snprintf(out, cap, "%s", cat_row(row) ? cat_row(row)->name : ""); }
void cat_row_seen(int row) { seen_calls++; if (row >= 0) rows[row].flags &= ~(unsigned)CAT_F_NEW, gen++; }
int cat_missing_ours(void) { return missing_ours; }
const char *cfg_value(const char *) { return "en"; }
const char *ov_language(void) { return "en-US"; }
const char *plat_ui_language(void) { return "en"; }
int plat_font_path(const char *, char *, size_t) { return 0; }
int64_t plat_file_size(const char *) { return -1; }
unsigned cfg_version(void) { return 1; }
void rt_log(const char *, ...) {}
void menu_text_begin(const char *, const char *, int, int, uint32_t, int) { entries++; }
int menu_text_poll(char *out, size_t cap) { snprintf(out, cap, "%s", entry_text.c_str()); return entry_answer; }
}
static bool covers_wait;   // the picture thread is still at them
CatCover catalog_picture(const char *, int) { return CatCover{0, ImVec2(0, 0), ImVec2(1, 1), !covers_wait}; }

// ---- a mod's page: which one is open, and the bar's X
static int page_row = -1;
static std::string page_note;
void catalog_page_open(int row, const char *) { page_row = row, ImGui::SetNavCursorVisible(false); }   // hidden, as on the real one
void catalog_page_close(void) { page_row = -1; }
bool catalog_page_shown(void) { return page_row >= 0; }
void catalog_page_note(const char *t, bool) { page_note = t; }
int catalog_page_row(void) { return page_row; }
void catalog_page_draw(float, bool, float, void (*toggle)(int), kit::CardCover (*)(const CatRow *)) {
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) toggle(page_row);
}
int catalog_page_hints(kit::Hint *, int) { return 0; }
bool catalog_page_holds_keys(void) { return false; }

#include "menu_pad_last_stub.h"

// ---- driving it
static int checks, failures;
static void check(bool yes, const char *name) {
    checks++;
    if (!yes) failures++, printf("FAIL %s\n", name);
}
// The check marks of mods that are on (kit::on_mark): their teal plates in the draw lists.
static int marks() {
    int n = 0;
    for (const ImDrawList *l : ImGui::GetDrawData()->CmdLists)
        for (const ImDrawVert &v : l->VtxBuffer) n += v.col == kit::kOnFill;
    return n / 4;
}
static bool pad_page;   // draw F1 > Mods' banner instead of the window
static bool game_page;  // and F1 > Game's notices
static float game_page_height;
static void frame() {
    drawn.clear();
    catalog_window_text_poll();
    ImGui::NewFrame();
    menu_pad_frame();
    if (!catalog_window_draw(0.8f) && pad_page) {
        ImGui::SetNextWindowSize(ImVec2(1200, 760));
        ImGui::Begin("##f1");
        catalog_launch_pad(0.8f, false);
        ImGui::End();
    }
    if (!g_shown && game_page) {
        static const char *const ids[] = {"alpha", "gamma", "not-there", "beta"};
        moved_rows.clear();
        ImGui::Begin("##game");
        const float y = ImGui::GetCursorPosY();
        catalog_moved_rows(ids, 4);
        game_page_height = ImGui::GetCursorPosY() - y;   // opt_moved's stub takes none
        ImGui::End();
    }
    ImGui::Render();
}
static void frames(int n) { while (n--) frame(); }
static void press(ImGuiKey k) {
    ImGui::GetIO().AddKeyEvent(k, true);
    frames(2);
    ImGui::GetIO().AddKeyEvent(k, false);
    frames(4);
}
static const ImGuiKey A = ImGuiKey_GamepadFaceDown, B = ImGuiKey_GamepadFaceRight, X = ImGuiKey_GamepadFaceUp, Y = ImGuiKey_GamepadFaceLeft,
                     UP = ImGuiKey_GamepadDpadUp;
static void click(const char *text) {
    const Drawn *d = find_text(text);
    if (!d) return;
    ImGuiIO &io = ImGui::GetIO();
    io.AddMousePosEvent(d->x + 4, d->y + 6);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMouseButtonEvent(0, false);
    frame();
    io.AddMousePosEvent(-1, -1);
    frame();
}
static CatRow *add(const char *id, const char *name, int on, unsigned flags) {
    CatRow *r = &rows[row_count++];
    memset(r, 0, sizeof *r);
    snprintf(r->id, sizeof r->id, "%s", id), snprintf(r->name, sizeof r->name, "%s", name);
    snprintf(r->tagline, sizeof r->tagline, "Pitch of %s", name);
    r->on = on, r->flags = flags, r->load_rank = 0;
    return r;
}
static void needs(const char *who, const char *id) {
    CatRow *r = &rows[cat_find(who)];
    snprintf(r->needs[r->need_count].id, CAT_ID, "%s", id), r->needs[r->need_count++].state = CAT_DEP_MISSING;
}
static void start() {
    if (g_shown) catalog_window_hide();
    row_count = set_count = set_on_calls = seen_calls = missing_ours = 0, pad_page = false;
    page_row = -1, page_note.clear();
    refuse_id.clear(), refuse_why = refusal = room = 0, needs_too = clashes[0] = clashes[1] = NULL, calls.clear();
    add("alpha", "Alpha", 1, CAT_F_DATA);
    add("beta", "Beta", 1, CAT_F_DATA);
    add("gamma", "Gamma", 0, CAT_F_DATA);
    add("avail-a", "Avail A", 0, CAT_F_AVAILABLE);
    gen++;
    g_sort = CAT_SORT_DEFAULT;
    catalog_window_show();
    ImGui::SetNavCursorVisible(true);
    frames(6);
    press(ImGuiKey_GamepadL3);   // the pad was used last
}
static void go(const char *id) { g_focus = cat_find(id); frames(5); }

// Only what is installed has a card and counts.
static void installed_mods_only() {
    start();
    check(seen("Alpha") && seen("Gamma") && !seen("Avail A") && seen("3 of 3"), "a card for each installed mod, none for one of the library");
    g_filter.author[0] = 0, snprintf(g_filter.query, sizeof g_filter.query, "Avail"), frames(3);
    check(!seen("Avail A") && seen("0 of 3"), "nor when it is searched for");
}

static void x_switches_and_a_opens() {
    start();
    go("gamma"), press(X);
    check(rows[2].on && set_on_calls == 1 && seen_calls == 1, "X turns it on, and it is not new any more");
    press(ImGuiKey_Space);
    check(!rows[2].on, "Space turns it off");
    press(A);
    check(page_row == 2 && set_on_calls == 2, "A opens its page");
    press(X);
    check(rows[2].on, "where X switches it too");
    press(B);
    check(page_row < 0 && g_shown, "B: the cards");
    click("Gamma");
    check(page_row == 2 && set_on_calls == 3, "a click opens it too");
    press(B), press(ImGuiKey_Enter);
    check(page_row == 2, "and Enter");
    refuse_id = "gamma", press(X);
    check(page_note.find("Gamma stayed as it was") != std::string::npos && rows[2].on, "a refusal is told on the page");
    refuse_id.clear(), press(X);
    check(page_note.empty() && !rows[2].on, "and gone once the switch works");
}

// LB / RB on a page go through the order the grid had when it opened, whatever changes under it.
static void a_page_keeps_its_neighbors() {
    start();
    rows[1].flags |= CAT_F_NEW, gen++;
    frames(4);
    static int order[CAT_MODS_MAX];
    const int n = list_rows(order, NULL);
    int at = 0;
    for (int i = 0; i < n; i++) if (order[i] == 1) at = i;
    const int next = order[(at + 1) % n], before = order[(at + n - 1) % n];
    go("beta");
    press(A);
    check(page_row == 1, "beta's page");
    frames(2);
    rows[1].flags &= ~(unsigned)CAT_F_NEW, rows[1].on = !rows[1].on, gen++;   // the marks of the last look go; it changes its place
    static int fresh[CAT_MODS_MAX];
    const int m = cat_query(&g_filter, (CatSort)g_sort, fresh, CAT_MODS_MAX);
    int now_at = 0;
    for (int i = 0; i < m; i++) if (fresh[i] == 1) now_at = i;
    check(fresh[(now_at + 1) % m] != next || fresh[(now_at + m - 1) % m] != before, "the order did change (or this checks nothing)");
    press(ImGuiKey_GamepadR1);
    check(page_row == next, "RB: the neighbor it had at the opening");
    press(ImGuiKey_GamepadL1);
    press(ImGuiKey_GamepadL1);
    check(page_row == before, "LB: the one before it");
    // a link opened a mod: that page has no neighbors, and LB leads nowhere
    start();
    g_filter.chips = CAT_CHIP_ON;
    frames(4);
    const int on = list_rows(order, NULL);
    check(on >= 2, "two mods are on");
    int out = -1;
    for (int i = 0; i < row_count && out < 0; i++) if (!rows[i].on) out = i;
    g_focus = order[on - 1];
    open_page(g_focus, true);
    frames(2);
    page_row = out;
    frames(2);
    press(ImGuiKey_GamepadL1), press(ImGuiKey_GamepadR1);
    check(page_row == out, "LB and RB on a linked page");
    press(B);
    check(page_row == order[on - 1], "B: the page that led there");
    press(ImGuiKey_GamepadL1);
    check(page_row == order[on - 2], "whose neighbors are back");
}

// The strip over a page: the mods beside it by name, its place in the list, a click on a side.
// B from a page puts the cursor on its mod's card, also when that is the card the page was opened from.
static void a_closed_page_gives_the_cursor_back() {
    start();
    for (int steps = 0; steps < 2; steps++) {
        for (int i = 0; i < 2; i++) {
            const int row = i ? cat_find("gamma") : 0;
            go(rows[row].id);
            check(g_focus == row, "the cursor is on the card");
            press(ImGuiKey_GamepadFaceDown);
            check(catalog_page_shown(), "A opens its page");
            if (steps) press(ImGuiKey_GamepadR1), press(ImGuiKey_GamepadL1);
            frames(30);
            press(ImGuiKey_GamepadFaceRight);
            frames(5);
            check(!catalog_page_shown() && g_focus == row, steps ? "stepped away and back: the cursor is on the card" : "back: the cursor is on the card");
        }
    }
}

// An install lands under an open page and the rows get other numbers: the way back is the mods', not the numbers'.
static void the_way_back_outlives_a_rebuild() {
    start();
    g_focus = 0;
    open_page(0);
    frames(2);
    page_row = 1;   // a link to Beta
    frames(2);
    check(g_page_depth == 1, "Beta's page, opened from Alpha's");
    memmove(rows + 1, rows, sizeof *rows * (size_t)row_count), row_count++;
    snprintf(rows[0].id, sizeof rows[0].id, "aaa"), snprintf(rows[0].name, sizeof rows[0].name, "Aaa");
    gen++, page_row = 2;   // the page follows its mod
    frames(3);
    check(g_page_depth == 1, "the new number is no new page");
    press(B);
    check(page_row == 1 && !strcmp(rows[page_row].id, "alpha"), "B: Alpha");
    press(B);
    check(page_row < 0 && g_shown, "then the cards");
    // the mod it came from is gone
    start();
    open_page(0);
    frames(2);
    page_row = 1;
    frames(2);
    memmove(rows, rows + 1, sizeof *rows * (size_t)--row_count), gen++, page_row = 0;
    frames(2);
    press(B);
    check(page_row < 0 && g_shown, "its page can't come back: the cards");
}

// Opened by its id from What's New: B goes back there, and no mods stand beside it.
static void a_page_opened_from_elsewhere() {
    start(), catalog_window_hide();
    check(catalog_window_lists_mod("beta") && !catalog_window_lists_mod("nowhere") && !catalog_window_lists_mod(NULL), "only a mod the catalog has");
    catalog_window_open_mod("beta"), frames(4);
    check(g_shown && page_row == 1 && !seen(" of 3"), "its page, without the strip");
    press(ImGuiKey_GamepadR1);
    check(page_row == 1, "RB leads nowhere");
    press(B);
    check(page_row < 0 && !g_shown, "B: the window closes, What's New is under it");
    start(), go("beta"), press(A), frames(2);
    check(seen(" of 3") && seen("LB"), "from the cards it has them");
    // What's New's page, then the cards by its author: from there on B goes back to the cards
    start();
    catalog_window_open_mod("beta"), frames(4);
    catalog_window_more_by("TechnoOerba"), frames(4);
    check(g_shown && page_row < 0, "more by: the cards");
    open_page(2), frames(4);
    check(page_row == 2, "a page from there");
    press(B);
    check(g_shown && page_row < 0, "B: the cards again, not What's New");
}

// F1 > Game, where features that are mods now had their rows.
static void f1_game_says_where_they_went() {
    start();
    snprintf(rows[0].author, sizeof rows[0].author, "Ann");
    catalog_window_hide();
    const uint64_t read = gen;
    const int n = row_count;
    game_page = true, moved_focus.clear(), gen = 0, row_count = 0;
    frames(3);
    check(moved_rows.empty() && game_page_height > 0, "the first look, before the mods are read: no notice yet, and its room is kept");
    gen = read, row_count = n, frames(3);
    check(game_page_height == 0, "once they are read the notices stand there alone");
    check(moved_rows == "Alpha: now in the Mod Catalog\nGamma: now in the Mod Catalog\nBeta: now in the Mod Catalog\n",
          "a notice for each that is installed, on or off, in the order asked for; none for the others");
    check(moved_focus.empty() && set_on_calls == 0, "they take no cursor and change nothing");
    moved_press = "##mv_gamma";
    frames(4);
    check(g_shown && page_row == 2, "A opens its page");
    press(B);
    check(!g_shown && page_row < 0 && moved_focus == "##mv_gamma", "B: back on F1 > Game, on its notice");
    check(!g_back_to_pad, "nothing is left for F1 > Mods to take the cursor with");
    // to the cards from there: a page of theirs goes back to them, and they go back to F1 > Game
    moved_press = "##mv_gamma", moved_focus.clear(), frames(4);
    catalog_window_more_by("Ann"), frames(4);
    go("alpha"), press(A), press(B);
    check(g_shown && page_row < 0, "a page from the cards: B goes back to the cards");
    press(B);
    check(!g_shown && moved_focus == "##mv_gamma" && !g_back_to_pad, "B on the cards: F1 > Game");
    // F1 goes out of sight right after (What's New alone): the notice doesn't ask for the cursor when F1 is back later
    game_page = false, frames(10);
    game_page = true, moved_focus.clear(), frames(2);
    check(moved_focus.empty(), "F1 > Game drawn again later: the cursor is left alone");
    game_page = false;
}

// More by, on a page: the cards of that author.
static void more_by_an_author() {
    start();
    snprintf(rows[1].author, sizeof rows[1].author, "Ann"), snprintf(rows[2].author, sizeof rows[2].author, "Ann"), gen++, frames(3);
    go("beta"), press(A);
    catalog_window_more_by("Ann"), frames(4);
    check(page_row < 0 && seen("Beta") && seen("Gamma") && !seen("Alpha"), "the cards, the author's alone");
}

static void what_it_needs_is_asked() {
    start();
    needs("gamma", "beta"), rows[1].on = 0, gen++;
    go("gamma"), press(X);
    check(seen("Turn on Gamma?") && seen("Beta") && !set_on_calls, "asked first");
    press(B);
    check(!seen("Turn on Gamma?") && g_shown && !set_on_calls, "B: nothing changes, the window stays");
    press(X), press(A);
    check(rows[1].on && rows[2].on, "yes: both");
    start();
    needs("gamma", "nowhere"), go("gamma"), press(X);
    check(seen("Needs nowhere: not installed"), "what can't be: said");
    press(A);
    check(!set_on_calls && !rows[2].on, "and nothing went on");
}

static void a_box_answers_the_first_press() {
    const struct { ImGuiKey open, answer; const char *what; } ways[] = {
        {X, A, "a pad: the first A answers"}, {ImGuiKey_Space, ImGuiKey_Enter, "a keyboard: the first Enter answers"}};
    for (const auto &w : ways) {
        start();
        needs_too = "alpha", go("beta");
        press(w.open), press(B);
        ImGui::SetNavCursorVisible(false);
        press(w.open);
        check(seen("Turn off Beta?") && !set_on_calls, "the box is up");
        press(w.answer);
        check(set_on_calls == 2 && !seen("Turn off Beta?"), w.what);
    }
    start();   // X opens it and stays down
    needs_too = "alpha", go("beta");
    ImGui::GetIO().AddKeyEvent(X, true), frames(90);
    check(seen("Turn off Beta?") && !set_on_calls, "the X that opened the box does not answer it, held for long");
    ImGui::GetIO().AddKeyEvent(X, false), frames(4);
    check(seen("Turn off Beta?") && !set_on_calls, "nor let go");
    press(A);
    check(set_on_calls == 2, "A does");
}

static void the_caps_are_of_the_device_in_use() {
    for (const bool pad : {true, false, true}) {
        start();
        catalog_window_hide(), frames(3);
        press(pad ? A : ImGuiKey_Enter);
        catalog_window_show(), frame();
        check(seen("Ctrl+F") != pad, pad ? "opened with a pad: its buttons at once" : "opened with a key: the keys");
    }
}

static void switched_cards_stay() {
    start();
    g_filter.chips = CAT_CHIP_ON;
    frames(4);
    go("beta");
    press(X);
    check(!rows[1].on && seen("Beta"), "turned off under the On filter, the card stays");
    check(g_away[1] && g_focus == 1, "dimmed, the cursor on it");
    press(X);
    check(rows[1].on && rows[0].on && !g_away[1], "X again undoes the same mod");
    press(X);
    // the rows are built anew with one more in front: the cursor stays on its mod
    memmove(rows + 1, rows, sizeof *rows * (size_t)row_count), row_count++;
    snprintf(rows[0].id, sizeof rows[0].id, "aaa"), snprintf(rows[0].name, sizeof rows[0].name, "Aaa");
    gen++;
    frames(4);
    press(X);
    check(rows[2].on && rows[0].on && rows[1].on, "also when the rows moved");
    press(X);
    g_filter.chips = 0;
    frames(3);
    g_filter.chips = CAT_CHIP_ON;
    frames(4);
    check(!seen("Beta"), "gone once the filter changes");
    // no filter: the order holds too (the default order puts mods that are on first)
    start();
    snprintf(rows[2].name, sizeof rows[2].name, "Aachen"), gen++;   // first by name once it is on
    frames(3);
    const float x = find_text("Aachen")->x, y = find_text("Aachen")->y;
    go("gamma");
    press(X);
    check(rows[2].on && find_text("Aachen")->x == x && find_text("Aachen")->y == y, "a card doesn't move when it is switched");
}

// A refused switch says which mod and why; the general words when nobody knows why.
static void a_refusal_says_why() {
    start();
    go("gamma");
    refuse_id = "gamma", refuse_why = MODLIB_WHY_CANT_WRITE;
    press(X);
    check(seen("Gamma stayed as it was: The mods folder could not be written to.") && !seen("refused the change"), "the list could not be written");
    refuse_why = MODLIB_WHY_LUA_LIMIT;
    press(X);
    check(seen("Gamma stayed as it was: Only 64 script mods"), "one Lua mod too many");
    refuse_why = 0;
    press(X);
    check(seen("Gamma stayed as it was: the mod refused the change"), "no reason known");
    refusal = MODLIB_WHY_CANT_WRITE;   // left by a switch nobody asked about, a profile's say
    press(X);
    check(seen("the mod refused the change"), "never another switch's reason");
    // one of the mods the plan lists is the one refused
    start();
    needs_too = "alpha", refuse_id = "alpha", refuse_why = MODLIB_WHY_CANT_WRITE;
    go("beta");
    press(X);
    press(A);
    check(rows[1].on && seen("Alpha stayed as it was: The mods folder") && !seen("Beta stayed"), "the mod that was refused is named, and Beta stays on with it");
    needs_too = NULL;
}

static void off_is_a_filter() {
    start();
    click("Off");
    frames(3);
    check(g_filter.chips == CAT_CHIP_OFF && seen("Gamma") && !seen("Alpha") && !seen("Beta") && !seen("Avail A"), "Off: the installed mods that are not on, none that isn't here");
    check(kChips[2].chip == CAT_CHIP_OFF && chip_count(2) == 1 && chip_count(1) == 2 && chip_count(0) == 3, "the counts");
    click("On");
    frames(3);
    check(g_filter.chips == CAT_CHIP_ON && seen("Alpha") && !seen("Gamma"), "On lets go of Off: no empty list");
    click("Off");
    g_filter.chips |= CAT_CHIP_ATTENTION;
    click("On");
    check(g_filter.chips == (CAT_CHIP_ON | CAT_CHIP_ATTENTION), "the other filters stay");
    click("On");
    check(g_filter.chips == CAT_CHIP_ATTENTION, "picked again: it goes");
}

static void the_banner_comes_whole() {
    start();
    installs_asked = 0;
    catalog_window_hide();
    const int all = row_count;
    pad_page = false, frames(2);
    pad_page = true, row_count = 0, covers_wait = true, gen++;
    frames(5);
    check(installs_asked > 0, "the first look at the banner starts the list");
    check(!seen("Open the Mod Catalog"), "nothing is said of mods not read yet");
    row_count = all, gen++, frames(5);
    check(!seen("Open the Mod Catalog"), "nor drawn while covers load");
    covers_wait = false, frame();
    check(seen("Open the Mod Catalog") && seen("3 mods, 2 on"), "then all of it in one frame");
    covers_wait = true, frames(3);
    check(seen("Open the Mod Catalog"), "a cover that comes later hides nothing");
    pad_page = false, frames(3), covers_wait = false, pad_page = true, frame();
    check(seen("Open the Mod Catalog"), "back with the covers still held: at once");
    pad_page = false, frames(3), covers_wait = true, pad_page = true, frames(30);
    check(!seen("Open the Mod Catalog"), "a cover that takes long");
    frames(40);
    check(seen("Open the Mod Catalog"), "is not waited for past a second");
    covers_wait = pad_page = false;
}

static void a_check_mark_says_on() {
    start();
    go("gamma");
    check(marks() == 2 && words("On") == 1 && words("Off") == 1, "two on, one off; On and Off are only the filters");
    press(X);
    check(rows[2].on && marks() == 3, "turned on: it gets its mark");
    press(X);
    check(!rows[2].on && marks() == 2, "turned off: it loses it");
}

static void a_question_keeps_its_mods() {
    start();
    needs_too = "alpha";
    go("beta");
    press(X);
    check(seen("Turn off Beta?") && rows[1].on, "asked first");
    memmove(rows + 1, rows, sizeof *rows * (size_t)row_count), row_count++;   // the rows are built anew under the box
    snprintf(rows[0].id, sizeof rows[0].id, "aaa"), snprintf(rows[0].name, sizeof rows[0].name, "Aaa");
    gen++;
    frames(3);
    check(seen("Turn off Beta?"), "the same question");
    press(A);
    check(!rows[2].on && !rows[1].on && rows[0].on, "the answer is for the mods it named");
    needs_too = NULL;
}

static void filters_at_the_opening() {
    start();
    g_filter = CatFilter{CAT_CHIP_ON, CAT_CATEGORY_OTHER, "", "Beta", 0};
    frames(4), press(B);
    check(!g_shown, "B closes it");
    pad_page = true, frames(12);
    press(A);
    check(g_shown, "the banner has the cursor again, and A opens it");
    check(seen("Alpha") && seen("Gamma") && !g_filter.query[0] && g_filter.category < 0, "with no filters");
    // nothing passes: said, with a way out
    snprintf(g_filter.query, sizeof g_filter.query, "zzz"), frames(4);
    check(g_no_match && !seen("Gamma"), "no card");
    press(A), frames(3);
    check(seen("Gamma") && !g_filter.query[0], "A on Clear shows them again");
}

static void a_pads_search() {
    start();
    entries = 0, press(Y);
    check(entries == 1 && g_search_entry, "Y opens the menu's text entry");
    entry_text = "gam", entry_answer = 1, frames(12), entry_answer = 0;
    check(!g_search_entry && !strcmp(g_filter.query, "gam") && seen("Gamma") && !seen("Alpha"), "its answer is the search");
    press(X);
    check(rows[2].on, "with the cursor on the first result");
    press(Y), entry_text = "other", entry_answer = -1, frames(2), entry_answer = 0;
    check(!g_search_entry && !strcmp(g_filter.query, "gam"), "canceled: the search stays");
}

// A setting the search finds leads to its mod's page.
static void a_setting_leads_to_its_mod() {
    start();
    memset(sets, 0, sizeof sets), set_count = 1, sets[0].row = 1;
    snprintf(sets[0].key, sizeof sets[0].key, "speed"), snprintf(sets[0].label, sizeof sets[0].label, "Walking speed"), snprintf(sets[0].value, sizeof sets[0].value, "fast");
    gen++, snprintf(g_filter.query, sizeof g_filter.query, "walking"), frames(4);
    check(seen("Walking speed") && seen("fast"), "found by its label, with its value");
    snprintf(rows[1].tagline, sizeof rows[1].tagline, "walking"), gen++, frames(4);
    click("Walking speed"), frames(8);
    check(page_row == 1, "its mod's page");
    press(B), frames(4);
    check(page_row < 0 && !strcmp(g_filter.query, "walking"), "and back to what was found");
    rows[1].on = 0, gen++, g_filter.chips = CAT_CHIP_ON, frames(4);
    check(!seen("Walking speed"), "no setting of a mod the other filters leave out: picking it would lead to another card");
}

// What a mod clashes with goes off with it: after it, so nothing loses its place when the mod is refused, and before it only
// when there is no room for one more.
static void clashing_mods() {
    const auto go_on = [] { go("gamma"), press(X), press(A); };
    start();
    clashes[0] = "alpha";
    go_on();
    check(calls == " +gamma -alpha", "the mod goes on, then the one it clashes with off");
    start();
    clashes[0] = "alpha", refuse_id = "gamma";
    go_on();
    check(calls.empty() && rows[0].on, "refused: the one it clashes with is never touched");
    start();
    clashes[0] = "alpha", room = 2;
    go_on();
    check(calls == " -alpha +gamma" && !seen("stayed as it was"), "no room for one more: the one it clashes with makes some");
    start();
    clashes[0] = "alpha", clashes[1] = "beta", refuse_id = "beta", refuse_why = MODLIB_WHY_CANT_WRITE;
    go_on();
    check(calls == " +gamma -alpha -gamma +alpha" && rows[1].on && seen("Beta stayed as it was"), "one of them won't go off: all is as it was");
    // more are on than there is room for: neither can come back, and the note says so
    start();
    clashes[0] = "alpha", room = 1;
    go_on();
    check(calls == " -alpha" && seen("Alpha is off now and couldn't be turned on again. Gamma stayed as it was"), "one that can't come back is named");
    start();
    clashes[0] = "alpha", room = 1;
    go("gamma"), press(A), press(X), press(A);
    check(page_row == 2 && calls == " -alpha" && page_note.find("Alpha is off now and couldn't be turned on again. Gamma stayed") == 0, "on its page too");
    start();
    clashes[0] = "alpha", room = 1, rows[0].health = CAT_HEALTH_BLOCKED;
    go_on();
    check(calls.empty() && rows[0].on, "one that could not come back is not turned off to make room");
    // no room even then, and the one it clashes with has parts: those that were on come back, no others
    start();
    clashes[0] = "alpha", room = 2, rows[0].flags |= CAT_F_PARTS, set_count = 2;
    memset(sets, 0, sizeof sets);
    for (int i = 0; i < 2; i++) snprintf(sets[i].key, sizeof sets[i].key, "part-%d", i), snprintf(sets[i].stored, sizeof sets[i].stored, "b:%d", i);
    refuse_id = "gamma", refuse_why = MODLIB_WHY_LUA_LIMIT;
    go_on();
    check(calls == " -alpha +part-1" && rows[0].on && !rows[2].on && seen("Gamma stayed as it was: Only 64 script mods"), "refused again: the part that was on is on again");
}

// A mod that needs others goes on with all of them or not at all, and the box names whole mods.
static void all_or_nothing() {
    start();
    CatRow &r = rows[2];
    r.on = rows[0].on = rows[1].on = 0, r.need_count = 2, gen++;
    snprintf(r.needs[0].id, sizeof r.needs[0].id, "alpha"), snprintf(r.needs[1].id, sizeof r.needs[1].id, "beta");
    refuse_id = "beta", refuse_why = MODLIB_WHY_LUA_LIMIT;
    go("gamma");
    press(X);
    press(A);
    check(!r.on && !rows[0].on && !rows[1].on, "one it needs is refused: neither it nor the other stays on");
    check(seen("Beta stayed as it was: Only 64 script mods"), "and that one is named");
    refuse_id.clear();
    static int many[40];
    const int was = row_count;
    for (int &m : many) m = 1;
    snprintf(rows[1].name, sizeof rows[1].name, "A-mod-with-quite-a-long-name");
    pad_page = false;
    ImGui::NewFrame(), drawn.clear();
    ImGui::SetNextWindowSize(ImVec2(900, 700)), ImGui::Begin("##names"), names_line(many, NULL, 40), ImGui::End(), ImGui::Render();
    std::string all;
    for (const Drawn &d : drawn) all += d.text + " ";
    int whole = 0;
    for (size_t at = 0; (at = all.find("A-mod-with-quite", at)) != std::string::npos; at++) whole++;
    char rest[32];
    snprintf(rest, sizeof rest, "and %d more", 40 - whole);
    check(whole > 5 && all.find(rest) != std::string::npos, "names that don't fit are counted");
    row_count = was;
}

static void our_missing_folder_is_said() {
    start();
    check(!seen(menu_text(UI_CAT_OURS_MISSING)), "nothing to say");
    missing_ours = 1, frames(2);
    check(seen(std::string(menu_text(UI_CAT_OURS_MISSING)).substr(0, 20).c_str()), "the build's own mods are not there");
}

static void a_cards_words() {
    start();
    CatRow &r = rows[0];
    r.category = CAT_CATEGORY_QOL, r.cats = 1u << CAT_CATEGORY_QOL | 1u << CAT_CATEGORY_BATTLE;
    const int cat = times("Quality of life"), battle = times("Battle");
    snprintf(r.author, sizeof r.author, "Ann Author"), r.flags |= CAT_F_NEW;
    gen++, frames(3);
    check(times("Quality of life") == cat + 1 && times("Battle") == battle + 1 && seen("Ann Author"), "both categories and the author");
    check(times("NEW") == 1, "and that it is new");
    snprintf(r.author, sizeof r.author, "An author with a very long name, longer than any card is wide on any screen");
    gen++, frames(3);
    check(times("Quality of life") == cat + 1, "the first category stays with a long author");
}

static void x_presses_nothing_else() {
    start();
    for (int i = 0; i < 5 && g_ctl_word != UI_CAT_FILTER; i++) press(UP);   // from the cards up to the chips
    check(g_ctl_word == UI_CAT_FILTER, "on a chip");
    press(ImGuiKey_GamepadDpadRight);
    const unsigned chips = g_filter.chips;
    press(X), press(ImGuiKey_Space);
    check(g_filter.chips == chips && !set_on_calls, "X and Space leave the filter as it is");
    press(A);
    check(g_filter.chips != chips, "A picks it");
}

// Ctrl+F and / put the text cursor in the search box, on top of what is there, and what is typed then is text, not the
// window's keys.
static void the_keyboard_finds_the_search() {
    ImGuiIO &io = ImGui::GetIO();
    for (int slash = 0; slash < 2; slash++) {
        start();
        go("beta");   // the cursor on a card, the pad used last
        if (!slash) io.AddKeyEvent(ImGuiMod_Ctrl, true);
        if (slash) io.AddKeyEvent(ImGuiKey_Slash, true), io.AddKeyEvent(ImGuiKey_Slash, false), io.AddInputCharacter('/'), frames(6);   // as the window sends it
        else press(ImGuiKey_F);
        if (!slash) io.AddKeyEvent(ImGuiMod_Ctrl, false), frames(2);
        check(io.WantTextInput, slash ? "/ goes to the search box" : "Ctrl+F goes to the search box");
        check(!g_filter.query[0], "the key that called it isn't in it");
        for (const char *c = "mi"; *c; c++) io.AddInputCharacter(*c), press((ImGuiKey)(ImGuiKey_A + (*c - 'a')));
        check(!strcmp(g_filter.query, "mi"), "letters typed there are text");
        press(ImGuiKey_Escape), press(ImGuiKey_Escape);
        check(!io.WantTextInput, "Esc lets go of it");
    }
    press(ImGuiKey_GamepadL3);
}

int main(void) {
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1280, 800), io.DeltaTime = 1.0f / 60, io.IniFilename = NULL;
    menu_nav_setup();
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    io.Fonts->Build();
    installed_mods_only();
    x_switches_and_a_opens();
    a_page_keeps_its_neighbors();
    a_closed_page_gives_the_cursor_back();
    the_way_back_outlives_a_rebuild();
    a_page_opened_from_elsewhere();
    f1_game_says_where_they_went();
    more_by_an_author();
    what_it_needs_is_asked();
    a_box_answers_the_first_press();
    the_caps_are_of_the_device_in_use();
    switched_cards_stay();
    a_refusal_says_why();
    off_is_a_filter();
    the_banner_comes_whole();
    a_check_mark_says_on();
    a_question_keeps_its_mods();
    filters_at_the_opening();
    a_pads_search();
    a_setting_leads_to_its_mod();
    clashing_mods();
    all_or_nothing();
    our_missing_folder_is_said();
    a_cards_words();
    x_presses_nothing_else();
    the_keyboard_finds_the_search();
    ImGui::DestroyContext();
    if (!failures) printf("ok %d\n", checks);
    else printf("%d of %d checks failed\n", failures, checks);
    return failures;
}
