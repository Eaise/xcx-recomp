// A mod's page in the mod catalog (catalog_page.h):
//
// Left pane: the name, the author and the tagline, the action bar (a switch and what the mod's state means), the chips
// (categories, version, where it is from, Save safe), then three tabs that LT / RT switch, or the cursor on them:
//   - Overview: the mod's README (ui/catalog_readme.cpp); without one the card's points and what the mod adds.
//   - Versions: its CHANGELOG, with a mark on the version that is here; a dot on the tab while the player hasn't read it.
//   - Credits: the card's author, mod.json "credits" groups, and the links.
// Right pane: the gallery (the cover, the pictures, the video link's own thumbnail), then Compatibility (health, needs,
// clashes, co-op, when it takes effect) and, where the card has a measurement (our own mods only), Performance: a line
// for a PC, one for a Steam Deck.
//
// Keys: X turns the mod on or off; Y is "Show me how"; RIGHT moves into the right pane, where LEFT / RIGHT step the
// pictures, UP / DOWN reach the Compatibility links, A opens a picture large or a linked page, and B (or LEFT on the
// first picture) goes back. UP from the top of a tab goes to the tabs (LEFT / RIGHT change them), then to the action bar,
// then to what stands over the page. In a README UP / DOWN go from section to section, and A opens the works-with card
// they stop at. The left stick scrolls the text. The right stick is the right pane's on every tab:
// left / right the pictures, up / down scroll; R3 opens the picture large. LB / RB the previous / next mod (opened from
// the cards) and B back are the window's (catalog_window.cpp), which asks catalog_page_holds_keys first.
#include "ui/catalog_page.h"
#include "ui/catalog_page_parts.h"
#include "ui/catalog_window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "imgui_internal.h"   // SetKeyOwner, NavCursorVisible, PushItemFlag

#include "ui/catalog_covers.h"
#include "ui/catalog_readme.h"
#include "ui/catalog_tutorial.h"
#include "ui/menu_look.h"

extern "C" {
#include "builtin_mods.h"
#include "mod_catalog_card.h"
#include "mod_catalog_deps.h"
#include "mod_catalog_media.h"
#include "mod_catalog_notes.h"
#include "mod_catalog_source.h"
#include "mod_catalog_text.h"
#include "mod_language.h"
#include "mod_status.h"
#include "platform/platform.h"
#include "ui_plural.h"
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));   // host.h, which is C only
int menu_left_stick(float *x, float *y);   // ui/menu.h, which needs Vulkan's headers
}

using namespace catpage;

const UiTextId catpage::kAppliesText[4] = {UI_CAT_PAGE_APPLIES_LIVE, UI_CAT_PAGE_APPLIES_AREA, UI_CAT_PAGE_APPLIES_LOAD, UI_CAT_PAGE_APPLIES_RESTART};

// ---- state (menu thread only)

int catpage::g_row = -1;
char catpage::g_id[CAT_ID];
int catpage::g_tab;
int catpage::g_at;
int catpage::g_moved = -1;
bool catpage::g_right;
bool catpage::g_pad;
float catpage::g_scroll_to = -1;
std::vector<Stop> catpage::g_stops;
int catpage::g_stop = STOP_NONE;

static unsigned g_mark;              // CAT_F_NEW or CAT_F_UPDATED as its card said it when the page was opened: it says so until it is left
static uint64_t g_seen_gen;          // the rows (cat_generation) the page was last marked as seen in
static bool g_opening;               // not drawn since it was opened
static bool g_right_scrolls;         // the right pane is taller than its window (the footer shows Scroll there)
static int g_shot;                   // the gallery's picture: 0 the cover, 1.. a picture, then the video's slot
static int g_right_item;             // in the right pane: 0 the gallery, 1.. the Compatibility links
static int g_right_links;            // links drawn last frame
static bool g_files_again;           // the page opened: read the mod's files again (files_no)
static int g_link_hit = -1;          // A on a link this frame: its number
static bool g_right_opens;           // the right pane's link under the cursor leads somewhere (a mod that is not here has no page)
static bool g_notes_all;             // the notes for the mod's author: the ones past the first few show too
static bool g_full_ask;              // open the full-screen picture at the next popup point
static int g_took_back = -1;         // the frame the page used B itself (the window must not go back too)
static char g_say[512];              // the action bar's line for a while (catalog_page_note)
static double g_say_until;
static bool g_say_plain;             // it is no fault: dim, not amber
// A box over the page shows Dear ImGui's cursor (kit::box_begin). Once it is gone the page's A is the page's again, not a button's over it.
static bool g_boxed, g_cursor_was;
static ImGuiID g_owner_id;           // the page's id as the owner of the X button
static int g_body_tab = -1;          // the tab whose body was drawn last (a tab change starts at the top)
static bool g_up_held;               // UP brought the cursor to the tabs or the bar and is still down: it goes no further until pressed again
static float g_page_top;             // where the page starts on the screen: what is above it is the window's
static float g_head_y = -1;          // the heading the D-pad went to last, which may be too far down to stand at the top
static bool g_pane_top;              // a picture was stepped to: the right pane shows it
void catpage::cursor_to(int at) {
    g_at = at, g_stop = STOP_NONE, g_moved = ImGui::GetFrameCount(), g_up_held = true;
    if (at != AT_BODY) ImGui::SetNavCursorVisible(false);
}
void catalog_page_note(const char *text, bool plain) {
    g_say_plain = plain;
    snprintf(g_say, sizeof g_say, "%s", text);
    g_say_until = ImGui::GetTime() + 8.0;
}

void catalog_page_open(int row) {
    const CatRow *r = cat_row(row);
    if (!r) return;
    g_row = row;
    g_opening = true;
    snprintf(g_id, sizeof g_id, "%s", r->id);
    g_say[0] = 0;
    g_tab = TAB_OVERVIEW, g_at = AT_BODY, g_stop = STOP_NONE, g_head_y = -1;
    g_shot = 0;
    g_right = false, g_right_item = 0;
    g_notes_all = false;
    g_full_ask = false;
    g_files_again = true;
    g_boxed = false;
    g_scroll_to = -1, g_body_tab = -1;
    ImGui::SetNavCursorVisible(false);   // the keys start on the page, not on a button above it that had them last
    rt_log("catalog: page %s", r->id);
}

void catalog_page_close(void) {
    if (g_row >= 0) rt_log("catalog: page %s closed", g_id);
    g_row = -1;
    if (g_owner_id)
        for (ImGuiKey k : {ImGuiKey_GamepadFaceUp, ImGuiKey_GamepadFaceLeft, ImGuiKey_Space}) ImGui::SetKeyOwner(k, ImGuiKeyOwner_NoOwner);
}

// Dear ImGui's own cursor is on something drawn in this frame (it stays on the id of a strip that is gone).
static bool cursor_shown(void) { return GImGui->NavId && GImGui->NavIdIsAlive && GImGui->NavCursorVisible; }
// ... and that is over the page: the button of the restart bar or of an install's strip, which UP reaches.
static bool above_page(void) {
    ImGuiWindow *w = GImGui->NavWindow;
    return cursor_shown() && w && ImGui::WindowRectRelToAbs(w, w->NavRectRel[GImGui->NavLayer]).Max.y <= g_page_top + 1;
}
static bool has_switch(const CatRow *r);

// The keys the page itself answers to are kept from Dear ImGui, which would move its cursor to that button, or press it, with the
// same press.
static void keep_keys(const CatRow *r) {
    if (ImGui::GetIO().WantTextInput) return;
    const auto keep = [](std::initializer_list<ImGuiKey> keys) { for (ImGuiKey k : keys) ImGui::SetKeyOwner(k, g_owner_id); };
    if (!ImGui::IsKeyDown(ImGuiKey_GamepadDpadUp) && !ImGui::IsKeyDown(ImGuiKey_UpArrow)) g_up_held = false;
    const bool above = above_page();
    if (!above) keep({ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow});
    keep({ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow});
    const bool top = !g_up_held && (g_at == AT_BAR || (g_at == AT_TABS && !has_switch(r)));   // UP goes on to what is over the page
    if (!above && !top) keep({ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow});
    // after a click in a pane, which takes no keys of Dear ImGui's, UP starts from the window
    if (!above && top && GImGui->NavWindow && (GImGui->NavWindow->Flags & ImGuiWindowFlags_NoNavInputs)) ImGui::FocusWindow(ImGui::GetCurrentWindow());
}

bool catalog_page_shown(void) { return g_row >= 0; }
int catalog_page_row(void) {   // by its id: the rows may have been built anew since the page was drawn
    if (g_row < 0) return -1;
    const CatRow *r = cat_row(g_row);
    return r && !strcmp(r->id, g_id) ? g_row : cat_find(g_id);
}
bool catalog_page_holds_keys(void) { return g_row >= 0 && g_took_back == ImGui::GetFrameCount(); }

bool catpage::popup_open(void) { return ImGui::IsPopupOpen((const char *)NULL, ImGuiPopupFlags_AnyPopupId); }
bool catpage::pressed(ImGuiKey pad, ImGuiKey key, bool repeat) {
    if (key >= ImGuiKey_A && key <= ImGuiKey_Z && ImGui::GetIO().KeyCtrl) key = ImGuiKey_None;   // Ctrl+Z is no Z
    return ImGui::IsKeyPressed(pad, repeat) || (key != ImGuiKey_None && ImGui::IsKeyPressed(key, repeat));
}

// ---- small pieces

static ImU32 health_col(int h) { return h == CAT_HEALTH_BLOCKED ? kit::kHealthBlocked : h == CAT_HEALTH_NOTE ? kit::kHealthNote : kit::kHealthOk; }

// The right pane's rows this frame (top and bottom in the pane's content, scroll included): the right stick steps by them.
// Recorded while g_rec is set.
struct RowSpan { float top, bot; };
static std::vector<RowSpan> g_rows, g_rows_prev;
static bool g_rec;
static float g_row_top;
static void row_begin(void) { g_row_top = ImGui::GetCursorPosY(); }
static void row_end(void) {
    if (g_rec) g_rows.push_back({g_row_top, ImGui::GetCursorPosY()});
}

void catpage::heading(const char *t, float scale) {
    ImGui::Dummy(ImVec2(0, px(6, scale)));
    row_begin();
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::Dummy(ImVec2(w, look::group_head(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), w, t, scale)));
    row_end();
}

void catpage::wrapped(const char *t, ImU32 col) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col));
    look::text_wrapped(t);   // breaks inside Chinese text too (ImGui's own wrap only at spaces)
    ImGui::PopStyleColor();
}

void catpage::dot_line(const char *t, ImU32 dot, ImU32 col, float scale) {
    row_begin();
    const float F = ImGui::GetFontSize(), d = px(4, scale);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + d + px(2, scale), p.y + F * 0.55f), d, dot, 16);
    ImGui::SetCursorScreenPos(ImVec2(p.x + px(22, scale), p.y));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col));
    look::text_wrapped(t);
    ImGui::PopStyleColor();
    row_end();
    ImGui::Dummy(ImVec2(0, px(2, scale)));
}

// A dot line another mod's page opens from: the mouse clicks it; the pad reaches it in the right pane (focused: the
// pane's cursor is on it). Returns true on a click. A long line wraps; the row grows to fit it.
static bool link_line(const char *id, const char *t, ImU32 dot, bool focused, float scale) {
    const float w = ImGui::GetContentRegionAvail().x, F = ImGui::GetFontSize();
    const float wrap = w - px(22, scale) - px(8, scale);
    const ImVec2 ts = ImGui::CalcTextSize(t, NULL, false, wrap);
    const float h = roundf(fmaxf(F * 1.45f, ts.y + F * 0.45f));
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    row_begin();
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h));
    row_end();
    ImGui::PopItemFlag();
    const bool hov = ImGui::IsItemHovered();
    if (focused && !ImGui::IsRectVisible(a, b)) ImGui::SetScrollHereY(0.8f);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (focused || hov) look::row_plate(dl, a, b, px(8, scale), scale, focused, hov);
    const float ty = roundf((a.y + b.y - ts.y) * 0.5f);
    dl->AddCircleFilled(ImVec2(a.x + px(6, scale), ty + F * 0.55f), px(4, scale), dot, 16);
    dl->AddText(ImGui::GetFont(), F, ImVec2(a.x + px(22, scale), ty), look::kText, t, NULL, wrap);
    return clicked;
}

// A title with Chinese, Japanese or Korean in it (any code point from U+3000 on, whose UTF-8 lead byte is 0xE3 or
// more): drawn as written, without letter spacing or capitals.
static bool wide_script(const char *s) {
    for (; *s; s++)
        if ((unsigned char)*s >= 0xE3) return true;
    return false;
}

float catpage::spaced_w(float size, const char *s, float sp) {
    float w = 0;
    int n = 0;
    for (const char *p = s; *p;) {
        unsigned c = 0;
        const int len = ImTextCharFromUtf8(&c, p, NULL);
        if (len <= 0) break;
        w += ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, p, p + len).x, n++;
        p += len;
    }
    return n ? w + sp * (n - 1) : 0;
}
void catpage::spaced_text(ImDrawList *dl, float size, ImVec2 at, ImU32 col, const char *s, float sp, bool bold) {
    ImFont *f = ImGui::GetFont();
    float x = roundf(at.x);
    for (const char *p = s; *p;) {
        unsigned c = 0;
        const int len = ImTextCharFromUtf8(&c, p, NULL);
        if (len <= 0) break;
        dl->AddText(f, size, ImVec2(x, roundf(at.y)), col, p, p + len);
        if (bold) dl->AddText(f, size, ImVec2(x + 1, roundf(at.y)), col, p, p + len);
        x += f->CalcTextSizeA(size, FLT_MAX, 0, p, p + len).x + sp;
        p += len;
    }
}
float catpage::spaced_caps(char *s, float size, float em) {
    if (wide_script(s)) return 0;
    cat_md_upper(s, strlen(s));
    return roundf(size * em);
}

bool catpage::font_has(const char *t) {
    for (const char *p = t; *p;) {
        unsigned c = 0;
        const int len = ImTextCharFromUtf8(&c, p, NULL);
        if (len <= 0 || !ImGui::GetFont()->FindGlyphNoFallback((ImWchar)c)) return false;
        p += len;
    }
    return true;
}

void catpage::monogram(ImDrawList *dl, ImVec2 c, float d, const char *name, float scale) {
    char mono[16];
    cat_author_initials(name, mono, sizeof mono);
    dl->AddCircleFilled(c, d * 0.5f, look::kCursor, 32);
    dl->AddCircle(c, d * 0.5f - px(1, scale), look::kRim, 32, px(2, scale));
    if (mono[0] && font_has(mono)) {
        const float ms = roundf(d * 0.44f);
        const ImVec2 mz = ImGui::GetFont()->CalcTextSizeA(ms, FLT_MAX, 0, mono);
        dl->AddText(ImGui::GetFont(), ms, ImVec2(roundf(c.x - mz.x * 0.5f), roundf(c.y - mz.y * 0.5f)), look::kText, mono);
    } else {
        dl->PushClipRect(ImVec2(c.x - d * 0.5f, c.y - d * 0.5f), ImVec2(c.x + d * 0.5f, c.y + d * 0.5f - px(2, scale)), true);
        dl->AddCircleFilled(ImVec2(c.x, c.y - d * 0.12f), d * 0.16f, look::kText, 20);
        dl->AddCircleFilled(ImVec2(c.x, c.y + d * 0.38f), d * 0.30f, look::kText, 24);
        dl->PopClipRect();
    }
}

ImU32 catpage::hue_col(int hue) {
    float r, g, b;
    ImGui::ColorConvertHSVtoRGB((float)(hue % 360) / 360.0f, 0.72f, 0.88f, r, g, b);
    return IM_COL32((int)(r * 255), (int)(g * 255), (int)(b * 255), 255);
}

// In whole pixels: its rows must not blur at 0.74x.
void catpage::fade(ImDrawList *dl, ImVec2 a, ImVec2 b, ImU32 col, bool from_a) {
    const ImVec2 p0(roundf(a.x), roundf(a.y)), p1(roundf(b.x), fmaxf(roundf(b.y), roundf(a.y) + 1));
    const ImU32 clear = col & ~IM_COL32_A_MASK, l = from_a ? clear : col, r = from_a ? col : clear;
    dl->AddRectFilledMultiColor(p0, p1, l, r, r, l);
}

float catpage::b_header(ImDrawList *dl, ImVec2 o, float width, char *title, int hue, float scale) {
    const ImU32 flourish = IM_COL32(90, 122, 140, 255);   // the lines at their solid end
    const float size = roundf(ImGui::GetFontSize() * 1.3f), sp = spaced_caps(title, size, 0.16f);
    const float tw = spaced_w(size, title, sp) + 1.0f, gap = px(14, scale), dm = px(10, scale);
    const float line = floorf((width - tw) * 0.5f) - gap - dm - px(4, scale);   // each side's line
    if (line < px(60, scale)) return 0;
    const float top = px(6, scale), h = roundf(size * 1.3f), th = fmaxf(1.0f, px(2, scale));   // whole pixels, 1 at least
    if (!dl) return top + h + px(6, scale);
    const float cy = roundf(o.y + top + roundf(h * 0.5f)), ly = cy - floorf(th * 0.5f), tx = o.x + roundf((width - tw) * 0.5f);
    spaced_text(dl, size, ImVec2(tx, o.y + top + roundf((h - size) * 0.5f)), look::kText, title, sp, true);
    fade(dl, ImVec2(o.x, ly), ImVec2(o.x + line, ly + th), flourish, true);
    fade(dl, ImVec2(o.x + width - line, ly), ImVec2(o.x + width, ly + th), flourish, false);
    const float r = roundf(dm * 0.5f);
    for (const float x : {tx - gap - dm * 0.5f, tx + tw + gap + dm * 0.5f}) {
        const float cx = roundf(x);
        dl->AddQuad(ImVec2(cx, cy - r), ImVec2(cx + r, cy), ImVec2(cx, cy + r), ImVec2(cx - r, cy), hue_col(hue), th);
    }
    return top + h + px(6, scale);
}

// The rows are built anew every few seconds whether anything changed or not, and most of what the page reads from a mod's folder
// can't be seen in them. This number moves only when the page's row or one of the files it reads did, or when a page opens: until
// then what was read holds, and what the log said is not said again.
static uint64_t g_files_no;
static struct FilesSeen {
    uint64_t gen;
    struct { int64_t size, mtime; } file[5];   // mod.json, the README and the CHANGELOG, and those of the menu's language
    CatRow row;
} g_files_seen;
uint64_t catpage::files_no(int row, const CatRow *r) {
    FilesSeen &s = g_files_seen;
    if (!g_files_again && s.gen == cat_generation() && !strcmp(s.row.id, r->id)) return g_files_no;
    const char *lang = menu_lang();
    char names[5][64] = {"mod.json", "README.md", "CHANGELOG.md"}, path[1024];
    if (lang) snprintf(names[3], sizeof names[3], "README.%s.md", lang), snprintf(names[4], sizeof names[4], "CHANGELOG.%s.md", lang);
    bool moved = g_files_again || memcmp(&s.row, r, sizeof *r);
    for (int i = 0; i < 5; i++) {
        int64_t size = -1, mtime = 0;
        if (!(r->flags & CAT_F_AVAILABLE) && names[i][0] && cat_source_file(row, names[i], path, sizeof path) && !plat_file_stat(path, &size, &mtime)) size = -1;
        moved |= s.file[i].size != size || s.file[i].mtime != mtime;
        s.file[i].size = size, s.file[i].mtime = mtime;
    }
    if (moved) g_files_no++;
    g_files_again = false, s.gen = cat_generation(), memcpy(&s.row, r, sizeof *r);
    return g_files_no;
}

// ---- the gallery's pictures (mod_catalog_media.h): the cover and up to CAT_SHOTS pictures, at the page's size

static Media g_media;

const Media &catpage::media_of(int row, const CatRow *r) {
    const uint64_t no = files_no(row, r);
    if (g_media.gen == no && !strcmp(g_media.id, r->id)) return g_media;
    g_media.gen = no;
    snprintf(g_media.id, sizeof g_media.id, "%s", r->id);
    int kinds[1 + CAT_SHOTS];
    const int n = 1 + r->shot_count;
    for (int i = 0; i < n; i++) {
        const char *rel = i ? r->shots[i - 1] : r->cover;
        g_media.path[i][0] = 0;
        if (rel[0]) cat_picture_path(row, rel, g_media.path[i], sizeof g_media.path[i]);
        g_media.bytes[i] = g_media.path[i][0] ? plat_file_size(g_media.path[i]) : -1;
        for (int k = 0; k < i; k++)
            if (!strcmp(g_media.path[k], g_media.path[i])) g_media.bytes[i] = -1;
        kinds[i] = i ? CAT_PIC_GALLERY : CAT_PIC_COVER;
    }
    g_media.cut = cat_media_budget_cut(g_media.bytes, kinds, n);
    if (g_media.cut < n) {
        char most[24];
        rt_log("catalog: %s: its pictures pass %s from picture %d on; those are not shown", r->id,
               cat_media_size(CAT_MEDIA_MOD_BYTES, most, sizeof most), g_media.cut);
    }
    return g_media;
}

void catpage::past_the_total(char *note, size_t cap) {
    char most[24];
    snprintf(note, cap, "past the mod's %s of pictures: skipped", cat_media_size(CAT_MEDIA_MOD_BYTES, most, sizeof most));
}

// Whether the page leaves out picture i (0 the cover) for the size of its file, with the reason in note. Known before
// the loader is asked: it reads the cover here at the gallery's size, where a gallery picture's limit would hold.
static bool media_skipped(const Media &m, int i, char *note, size_t cap) {
    const int kind = i ? CAT_PIC_GALLERY : CAT_PIC_COVER;
    if (i >= m.cut) return past_the_total(note, cap), true;
    return m.bytes[i] > (int64_t)cat_media_max_bytes(kind) && cat_media_judge(kind, (uint64_t)m.bytes[i], 0, 0, note, cap) == CAT_MEDIA_SKIP;
}

// The picture i of row r (0 the cover, 1.. the gallery) at the page's size, or a texture of 0. A cover the card does
// not give itself comes through the window's loader at the cards' size.
static kit::CardCover picture(int row, const CatRow *r, int i, kit::CardCover (*cover_of)(const CatRow *)) {
    const Media &m = media_of(row, r);
    char note[160];
    if (i > r->shot_count || media_skipped(m, i, note, sizeof note)) return kit::CardCover{};
    if (!m.path[i][0]) return i == 0 && cover_of ? cover_of(r) : kit::CardCover{};
    const CatCover c = catalog_picture(m.path[i], CAT_PIC_GALLERY);
    if (!c.tex && i == 0 && cover_of) return cover_of(r);   // the card's copy while the big one loads
    return kit::CardCover{c.tex, c.uv0, c.uv1};
}

static void draw_picture(ImDrawList *dl, const CatRow *r, const kit::CardCover &c, ImVec2 a, ImVec2 b, int seed) {
    if (c.tex) dl->AddImage(c.tex, a, b, c.uv0, c.uv1);
    else kit::cover_pattern(dl, a, b, r->hue, r->motif, seed);
}

// ---- what the page reads from the mod's own files, once as it opens and again when its row or its mod.json changes

// A mod put in by hand (a folder, a zip), its author's own copy most likely: the page tells what is wrong with its files.
static bool by_hand(const CatRow *r) { return r->source == CAT_SRC_IMPORTED && !(r->flags & (CAT_F_BUILTIN | CAT_F_AVAILABLE)); }

static struct Info {
    char id[CAT_ID], lang[16];
    uint64_t gen;
    CatCredits credits;
    ModNotes notes;   // for the author of a mod put in by hand
} g_info;

static void credits_of(int row, CatCredits *out) {
    out->count = 0;
    char path[1024];
    if (!cat_source_file(row, "mod.json", path, sizeof path)) return;
    uint64_t n = 0;
    char *t = (char *)plat_file_read(path, &n);
    if (!t) return;
    struct W { static void warn(void *ctx, const char *what) { rt_log("catalog: %s: mod.json %s", (const char *)ctx, what); } };
    cat_card_credits(t, (size_t)n, menu_lang(), out, W::warn, g_id);
    free(t);
}

static void info_of(int row, const CatRow *r) {
    const char *lang = menu_lang() ? menu_lang() : "en";
    const uint64_t no = files_no(row, r);
    if (g_info.gen == no && !strcmp(g_info.id, r->id) && !strcmp(g_info.lang, lang)) return;
    g_info.gen = no;
    snprintf(g_info.id, sizeof g_info.id, "%s", r->id);
    snprintf(g_info.lang, sizeof g_info.lang, "%s", lang);
    if (r->flags & CAT_F_AVAILABLE) g_info.credits.count = 0;   // no folder
    else credits_of(row, &g_info.credits);
    if (by_hand(r)) cat_notes_read_disk(r->id, &g_info.notes);
    else g_info.notes.count = g_info.notes.more = 0;
}

// ---- the right pane: the gallery, Compatibility, Performance

// The gallery's slots: the cover, the pictures, then the video link's own (a thumbnail with a badge; nothing plays).
static int gallery_slots(const CatRow *r) { return 1 + r->shot_count + (r->link_video[0] ? 1 : 0); }
static bool video_slot(const CatRow *r, int i) { return r->link_video[0] && i == 1 + r->shot_count; }

static void play_mark(ImDrawList *dl, ImVec2 a, ImVec2 b, float r) {
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    dl->AddCircleFilled(c, r, IM_COL32(5, 7, 11, 190), 32);
    dl->AddCircle(c, r, IM_COL32(236, 240, 244, 220), 32, 2.0f);
    dl->AddTriangleFilled(ImVec2(c.x - r * 0.35f, c.y - r * 0.5f), ImVec2(c.x - r * 0.35f, c.y + r * 0.5f), ImVec2(c.x + r * 0.55f, c.y),
                          IM_COL32(236, 240, 244, 240));
}

// The picture can be opened large: two corners pulled apart, at its bottom right.
static void enlarge_mark(ImDrawList *dl, ImVec2 b, float scale) {
    const float s = px(34, scale), in = px(9, scale), arm = px(7, scale), th = fmaxf(1.5f, 2.0f * scale);
    const ImVec2 q(b.x - px(8, scale), b.y - px(8, scale)), p(q.x - s, q.y - s);
    dl->AddRectFilled(p, q, IM_COL32(5, 7, 11, 200), px(4, scale));
    const ImVec2 u(q.x - in, p.y + in), v(p.x + in, q.y - in);   // the two corners
    const ImVec2 one[] = {ImVec2(u.x - arm, u.y), u, ImVec2(u.x, u.y + arm)}, two[] = {ImVec2(v.x + arm, v.y), v, ImVec2(v.x, v.y - arm)};
    dl->AddPolyline(one, 3, look::kText, 0, th);
    dl->AddPolyline(two, 3, look::kText, 0, th);
    dl->AddLine(u, v, look::kText, th);
}

// The slot's picture (the video's slot shows the cover under its mark).
static void slot_picture(ImDrawList *dl, int row, const CatRow *r, int i, ImVec2 a, ImVec2 b, int seed,
                         kit::CardCover (*cover_of)(const CatRow *)) {
    const bool video = video_slot(r, i);
    kit::CardCover c = picture(row, r, video ? 0 : i, cover_of);
    const float aspect = (b.x - a.x) / fmaxf(b.y - a.y, 1.0f);
    if (c.tex && aspect > 16.0f / 9.0f + 0.01f) {   // a box wider than 16:9: the picture's middle band
        const float keep = (16.0f / 9.0f) / aspect, mid = (c.uv0.y + c.uv1.y) * 0.5f, half = (c.uv1.y - c.uv0.y) * keep * 0.5f;
        c.uv0.y = mid - half, c.uv1.y = mid + half;
    }
    draw_picture(dl, r, c, a, b, seed + (video ? 0 : i));
}

static void gallery(int row, const CatRow *r, float scale, kit::CardCover (*cover_of)(const CatRow *)) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, F = ImGui::GetFontSize();
    const int n = gallery_slots(r), seed = (int)(r->added + 7u * (unsigned)r->id[0]);
    if (g_shot >= n) g_shot = 0;
    {   // the big picture: the pane's width at 16:9, so the whole picture shows uncropped;
        // Compatibility and Performance go below it, and the right pane scrolls to them when they don't fit
        const float h = roundf(w * 9.0f / 16.0f), pw = w;
        row_begin();
        const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + pw, a.y + h);
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
        if (ImGui::InvisibleButton("##hero", ImVec2(pw, h)) && !video_slot(r, g_shot)) g_full_ask = true;   // a click: large
        ImGui::PopItemFlag();
        const bool hov = ImGui::IsItemHovered();
        slot_picture(dl, row, r, g_shot, a, b, seed, cover_of);
        if (video_slot(r, g_shot)) play_mark(dl, a, b, px(34, scale));
        else if (hov || (g_right && g_right_item == 0)) enlarge_mark(dl, b, scale);
        if (g_right && g_right_item == 0) dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), look::kRim, 0, 0, 2.0f * scale);
        row_end();
    }
    if (n > 1) {   // the thumbnails: four across at least; nine at most and the video's
        const int slots = n > 4 ? n : 4;
        const float gap = px(6, scale), tw = floorf((w - gap * (slots - 1)) / slots), th = roundf(tw * 9.0f / 16.0f);
        ImGui::Dummy(ImVec2(0, px(2, scale)));
        row_begin();
        for (int i = 0; i < n; i++) {
            if (i) ImGui::SameLine(0, gap);
            const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + tw, a.y + th);
            ImGui::PushID(i);
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            if (ImGui::InvisibleButton("##shot", ImVec2(tw, th))) g_shot = i;
            ImGui::PopItemFlag();
            const bool hov = ImGui::IsItemHovered();
            ImGui::PopID();
            slot_picture(dl, row, r, i, a, b, seed, cover_of);
            if (video_slot(r, i)) {
                play_mark(dl, a, b, th * 0.22f);
                const char *v = menu_text(UI_CAT_P_VIDEO);
                kit::badge(dl, ImVec2(a.x + px(4, scale), a.y + px(4, scale)), v, scale, look::kText);
            }
            if (i != g_shot && !hov) dl->AddRectFilled(a, b, IM_COL32(0, 0, 0, 80));
            if (i == g_shot) dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), kTabLine, 0, 0, 3.0f * scale);
        }
        row_end();
    }
    {   // the caption: "1 of 4: the author's words", the video's link
        char t[CAT_LINK + CAT_LINE + 96];
        if (video_slot(r, g_shot)) snprintf(t, sizeof t, menu_text(UI_CAT_P_VIDEO_LINE), r->link_video);
        else if (g_shot >= 1 && r->shot_caption[g_shot - 1][0]) snprintf(t, sizeof t, menu_text(UI_CAT_P_PIC_OF_CAP), g_shot + 1, 1 + r->shot_count, r->shot_caption[g_shot - 1]);
        else if (n > 1) snprintf(t, sizeof t, menu_text(UI_CAT_P_PIC_OF), g_shot + 1, 1 + r->shot_count);
        else t[0] = 0;
        if (t[0]) {
            row_begin();
            const float fs = roundf(F * 0.8f);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, w, t);
            dl->PushClipRect(p, ImVec2(p.x + w, p.y + ts.y + px(4, scale)), true);
            dl->AddText(ImGui::GetFont(), fs, ImVec2(p.x, p.y + px(2, scale)), kSub, t, NULL, w);
            dl->PopClipRect();
            ImGui::Dummy(ImVec2(w, ts.y + px(4, scale)));
            row_end();
        }
    }
    if (!by_hand(r)) return;   // what the loader said about a picture past a limit
    const Media &m = media_of(row, r);
    for (int i = 0; i <= r->shot_count; i++) {
        const char *rel = i ? r->shots[i - 1] : r->cover;
        char note[160];
        if (!rel[0] || !m.path[i][0]) continue;
        if (!media_skipped(m, i, note, sizeof note)) snprintf(note, sizeof note, "%s", catalog_picture_note(m.path[i]));
        if (!note[0]) continue;
        char t[CAT_PATH + 200];
        snprintf(t, sizeof t, menu_text(UI_CAT_MEDIA_AUTHOR), rel, note);
        wrapped(t, kit::kHealthNote);
    }
    catalog_readme_skipped();
}

// On the Overview, under the pictures: what is wrong in the mod's own files, for its author. The worst first; past
// NOTES_FIRST the others are behind a row that opens, the right pane's item 1. Returns the items it took.
static int author_notes(float scale) {
    enum { NOTES_FIRST = 5 };
    const ModNotes &m = g_info.notes;
    if (g_tab != TAB_OVERVIEW || !m.count) return 0;
    heading(menu_text(UI_CAT_JOB_AUTHOR), scale);
    int shown = 0, items = 0;
    for (int severity = MOD_NOTE_ERROR; severity >= MOD_NOTE_INFO; severity--)
        for (int i = 0; i < m.count; i++) {
            if (m.note[i].severity != severity) continue;
            if (shown++ == NOTES_FIRST) {
                char t[96];
                if (g_notes_all) snprintf(t, sizeof t, "%s", menu_text(UI_CAT_JOB_AUTHOR_FEWER));
                else snprintf(t, sizeof t, menu_text(UI_CAT_JOB_AUTHOR_SHOW), m.count - NOTES_FIRST);
                items = 1;
                if (g_right_item == 1) g_right_opens = true;
                if (link_line("##notes", t, kit::kHealthNote, g_right && g_right_item == 1, scale) || g_link_hit == 1) g_notes_all = !g_notes_all;
            }
            if (shown > NOTES_FIRST && !g_notes_all) return items;
            char t[1000];
            row_begin();
            cat_note_place(&m.note[i], t, sizeof t);
            const float w = ImGui::GetContentRegionAvail().x;
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(w, look::draw_wrapped(ImGui::GetWindowDrawList(), p, w, roundf(ImGui::GetFontSize() * 0.8f), kSub, t)));
            cat_note_text(&m.note[i], t, sizeof t);
            wrapped(t, kit::kHealthNote);
            row_end();
            ImGui::Dummy(ImVec2(0, px(4, scale)));
        }
    if (m.more) {   // found, but not kept
        char t[96];
        snprintf(t, sizeof t, menu_text(UI_CAT_JOB_AUTHOR_MORE), m.more);
        row_begin();
        wrapped(t, kSub);
        row_end();
    }
    return items;
}

static void dep_line(const CatDep &d, char *out, size_t cap) {
    char words[CAT_VERSION * 4];
    cat_range_words(d.range, words, sizeof words);
    const char *st = menu_text(d.state == CAT_DEP_MET ? UI_CAT_PAGE_DEP_ON : d.state == CAT_DEP_OFF ? UI_CAT_PAGE_DEP_OFF
                               : d.state == CAT_DEP_WRONG_VERSION ? UI_CAT_PAGE_DEP_VERSION : UI_CAT_P_WORKS_MISSING);
    snprintf(out, cap, "%s%s%s  ·  %s", d.name[0] ? d.name : d.id, words[0] ? " " : "", words, st);
}

static ImU32 dep_col(int state) {
    return state == CAT_DEP_MET ? kit::kHealthOk : state == CAT_DEP_OFF || state == CAT_DEP_CONFLICT_ON ? kit::kHealthNote : kit::kHealthBlocked;
}

// The mod's text is of one language only, and the game runs in another ("" otherwise). The folders are read once as the page opens.
static const char *language_line(int row, const CatRow *r) {
    static char id[CAT_ID];
    static uint64_t gen;
    static ModLanguages l;
    static char line[300];
    if (const uint64_t no = files_no(row, r); strcmp(id, r->id) || gen != no) {
        snprintf(id, sizeof id, "%s", r->id), gen = no, l = {};
        if (!(r->flags & CAT_F_AVAILABLE)) mod_language_add_mod(&l, r->id);
        for (int i = 0; (r->flags & CAT_F_PARTS) && i < cat_setting_count(); i++) {
            char part[CAT_ID * 2 + 2];
            if (cat_setting(i)->row != row) continue;
            snprintf(part, sizeof part, "%s.%s", r->id, cat_setting(i)->key);
            mod_language_add_mod(&l, part);
        }
    }
    mod_language_line(&l, line, sizeof line);
    return line;
}

// Compatibility: the health, what it needs (each a link to that mod's page, the right pane's items after the link ones
// before them), what it clashes with, co-op, when a change takes effect. What needs it is not here: the
// question before it is turned off names those mods.
static void compatibility(int row, const CatRow *r, int link, float scale) {
    heading(menu_text(UI_CAT_PAGE_COMPAT), scale);
    // a health that only repeats an unmet need is said once, by that need's own line below (a link to it)
    bool said_below = false;
    for (int k = 0; r->health_why[0] && k < r->need_count; k++)
        if (r->needs[k].state != CAT_DEP_MET && (strstr(r->health_why, r->needs[k].id) || (r->needs[k].name[0] && strstr(r->health_why, r->needs[k].name))))
            said_below = true;
    if (r->health == CAT_HEALTH_OK) dot_line(menu_text(UI_CAT_PAGE_HEALTH_OK), kit::kHealthOk, look::kText, scale);
    else if (!said_below) dot_line(r->health_why[0] ? r->health_why : menu_text(UI_CAT_PAGE_HEALTH_NOTE), health_col(r->health), look::kText, scale);
    if (r->fyi[0]) dot_line(r->fyi, kit::kDim, kit::kDim, scale);
    if (const char *says = language_line(row, r); says[0]) dot_line(says, kit::kHealthNote, look::kText, scale);
    char status[MOD_STATUS_TEXT];   // the mod's line about the loaded save, unless the health says it already (rules left out)
    if (r->on && mod_status_line(r->id, status, sizeof status) && !(r->health_why[0] && !strncmp(status, r->health_why, strlen(r->health_why))))
        dot_line(status, kit::kDim, look::kText, scale);
    char t[CAT_NAME + CAT_VERSION * 4 + 400], d[CAT_NAME + CAT_VERSION * 4 + 300];
    for (int k = 0; k < r->need_count; k++) {
        dep_line(r->needs[k], d, sizeof d);
        snprintf(t, sizeof t, menu_text(UI_CAT_P_NEEDS), d);
        const int i = cat_dep_row(&r->needs[k]);
        ImGui::PushID(k);
        if (g_right_item == ++link) g_right_opens = i >= 0;
        if ((link_line("##need", t, dep_col(r->needs[k].state), g_right && g_right_item == link, scale) || g_link_hit == link) && i >= 0) catalog_page_open(i);
        ImGui::PopID();
    }
    for (int k = 0; k < r->conflict_count; k++) {
        const CatDep &c = r->conflicts[k];
        char words[CAT_VERSION * 4];
        cat_range_words(c.range, words, sizeof words);
        snprintf(d, sizeof d, "%s%s%s  ·  %s", c.name[0] ? c.name : c.id, words[0] ? " " : "", words,
                 menu_text(c.state == CAT_DEP_CONFLICT_ON ? UI_CAT_PAGE_DEP_CLASH : UI_CAT_PAGE_CLASH_OFF));
        snprintf(t, sizeof t, menu_text(UI_CAT_P_CLASHES), d);
        const int i = cat_find(c.id);
        ImGui::PushID(2000 + k);
        if (g_right_item == ++link) g_right_opens = i >= 0;
        if ((link_line("##clash", t, c.state == CAT_DEP_CONFLICT_ON ? kit::kHealthNote : kit::kDim, g_right && g_right_item == link, scale) || g_link_hit == link) && i >= 0)
            catalog_page_open(i);
        ImGui::PopID();
    }
    g_right_links = link;
    dot_line(menu_text(r->coop == CAT_COOP_LOCAL ? UI_CAT_PAGE_COOP_LOCAL : r->coop == CAT_COOP_UNKNOWN ? UI_CAT_COOP_PAGE : UI_CAT_PAGE_COOP_BOTH), r->coop == CAT_COOP_LOCAL ? kit::kHealthOk : kit::kHealthNote, look::kText, scale);
    const int ap = r->applies >= 0 && r->applies <= CAT_APPLIES_RESTART ? r->applies : 0;
    dot_line(menu_text(kAppliesText[ap]), ap == CAT_APPLIES_LIVE ? kit::kHealthOk : kit::kHealthNote, look::kText, scale);
}

// Performance: our mod's card in general words, on a PC and on a Steam Deck, each only from a measurement (never a
// guess); no section for a mod with neither.
static void performance(const CatRow *r, float scale) {
    if (!r->perf[0] && !r->perf_deck[0]) return;
    heading(menu_text(UI_CAT_P_PERFORMANCE), scale);
    if (r->perf[0]) dot_line(r->perf, kit::kHealthOk, look::kText, scale);
    if (r->perf_deck[0]) {
        char t[CAT_LINE + 64];
        snprintf(t, sizeof t, menu_text(UI_CAT_P_DECK), r->perf_deck);
        dot_line(t, kit::kHealthOk, look::kText, scale);
    }
}

// ---- the action bar

struct Bar {
    int sw;                 // the switch: 0 none (not installed), 1 on, 2 off, 3 waits (amber), 4 can't turn on (grey)
    bool sw_right;          // the knob at the right (on, or a wait to turn on)
    char head[CAT_LINE + 64];
    ImU32 head_col;
    const char *cap;        // a button cap before the line ("X"), NULL none
    char line[CAT_LINK + 300];
    ImU32 line_col;
};

// Its switch waits: for the next start, or for the next load of a save.
static bool switch_waits(const CatRow *r) {
    return (r->flags & CAT_F_PENDING) && (r->applies == CAT_APPLIES_RESTART || r->applies == CAT_APPLIES_LOAD);
}

static Bar bar_of(const CatRow *r) {
    Bar b = {};
    b.line_col = kSub, b.head_col = kOffText;
    if (r->flags & CAT_F_AVAILABLE) {
        snprintf(b.head, sizeof b.head, "%s", menu_text(UI_CAT_P_NOT_INSTALLED));
        b.head_col = look::kText;
        return b;
    }
    if (!r->on && r->health == CAT_HEALTH_BLOCKED) {   // can't turn on: the reason in red
        b.sw = 4;
        snprintf(b.head, sizeof b.head, "%s", r->health_why[0] ? r->health_why : menu_text(UI_CAT_P_CANT_ON));
        b.head_col = kBadText;
        snprintf(b.line, sizeof b.line, "%s", menu_text(UI_CAT_P_SEE_COMPAT));
        return b;
    }
    if (switch_waits(r)) {   // amber, X again undoes it
        b.sw = 3, b.sw_right = r->on;
        const bool start = r->applies == CAT_APPLIES_RESTART;
        snprintf(b.head, sizeof b.head, "%s", menu_text(r->on ? (start ? UI_CAT_P_ON_NEXT_START : UI_CAT_P_ON_NEXT_LOAD)
                                                              : (start ? UI_CAT_P_OFF_NEXT_START : UI_CAT_P_OFF_NEXT_LOAD)));
        b.head_col = kPendText;
        b.cap = g_pad ? "X" : "Space";
        snprintf(b.line, sizeof b.line, "%s", menu_text(UI_CAT_P_UNDO));
    } else if (r->on) {
        b.sw = 1, b.sw_right = true;
        snprintf(b.head, sizeof b.head, "%s", menu_text(UI_MENU_ON));
        b.head_col = kOnText;
        if (r->flags & CAT_F_BUILTIN) snprintf(b.line, sizeof b.line, "%s", menu_text(UI_CAT_P_BUILTIN_LINE));
        else {
            static const UiTextId kAt[] = {UI_CAT_P_AT_ONCE, UI_CAT_P_AT_AREA, UI_CAT_P_AT_LOAD, UI_CAT_P_AT_START};
            const int ap = r->applies >= 0 && r->applies <= CAT_APPLIES_RESTART ? r->applies : 0;
            if (r->scope == CAT_SCOPE_SAVE) snprintf(b.line, sizeof b.line, "%s · %s", menu_text(UI_CAT_P_ON_SAVE), menu_text(kAt[ap]));
            else {   // alone, so it starts the line
                snprintf(b.line, sizeof b.line, "%s", menu_text(kAt[ap]));
                if (b.line[0] >= 'a' && b.line[0] <= 'z') b.line[0] = (char)(b.line[0] - 'a' + 'A');
            }
        }
    } else {
        b.sw = 2;
        snprintf(b.head, sizeof b.head, "%s", menu_text(UI_MENU_OFF));
        b.cap = g_pad ? "X" : "Space";
        snprintf(b.line, sizeof b.line, "%s", menu_text(UI_CAT_P_OFF_LINE));
    }
    if (r->flags & CAT_F_PARTS) {   // this switch is every part's, and says so
        char t[sizeof b.head];
        snprintf(t, sizeof t, menu_text(UI_CAT_PN_WHOLE), b.head);
        snprintf(b.head, sizeof b.head, "%s", t);
    }
    return b;
}

// The cursor can go to the bar: it has a switch that works.
static bool has_switch(const CatRow *r) {
    const int sw = bar_of(r).sw;
    return sw && sw != 4;
}

// The switch: a rounded track and knob; green and glowing when on, amber while a change waits, greyed when
// it can't turn on. A click turns the mod on or off (through the window's confirm).
static bool draw_switch(ImDrawList *dl, ImVec2 a, const Bar &b, float scale) {
    const float w = px(84, scale), h = px(34, scale), r = h * 0.5f;
    const ImVec2 e(a.x + w, a.y + h);
    ImGui::SetCursorScreenPos(a);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    const bool clicked = ImGui::InvisibleButton("##switch", ImVec2(w, h)) && b.sw != 4;
    ImGui::PopItemFlag();
    ImU32 track = IM_COL32(38, 48, 60, 255), knob = IM_COL32(138, 150, 163, 255);
    if (b.sw == 1) {
        track = IM_COL32(29, 107, 90, 255), knob = IM_COL32(234, 255, 246, 255);
        for (int k = 3; k >= 1; k--)   // the glow
            dl->AddRect(ImVec2(a.x - k * 2.0f * scale, a.y - k * 2.0f * scale), ImVec2(e.x + k * 2.0f * scale, e.y + k * 2.0f * scale),
                        IM_COL32(47, 208, 160, 26), r + k * 2.0f * scale, 0, 2.0f * scale);
    } else if (b.sw == 3) {
        track = IM_COL32(90, 71, 32, 255), knob = IM_COL32(255, 226, 160, 255);
    } else if (b.sw == 4) {
        track = IM_COL32(38, 48, 60, 110), knob = IM_COL32(138, 150, 163, 110);
    }
    dl->AddRectFilled(a, e, track, r);
    const float kr = r - px(5, scale), kx = b.sw_right ? e.x - r : a.x + r;
    dl->AddCircleFilled(ImVec2(kx, a.y + r), kr, knob, 24);
    if (g_at == AT_BAR) dl->AddRect(ImVec2(a.x - px(5, scale), a.y - px(5, scale)), ImVec2(e.x + px(5, scale), e.y + px(5, scale)), look::kRim, r + px(5, scale), 0, 2.0f * scale);
    return clicked;
}

static void action_bar(int row, const CatRow *r, float scale, void (*toggle)(int)) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = ImGui::GetFont();
    const float w = ImGui::GetContentRegionAvail().x, F = ImGui::GetFontSize(), pad = px(18, scale);
    const float hs = roundf(F * 1.05f), ls = roundf(F * 0.78f);
    Bar b = bar_of(r);
    if (g_say[0] && ImGui::GetTime() < g_say_until) {
        snprintf(b.line, sizeof b.line, "%s", g_say);
        b.line_col = g_say_plain ? kit::kDim : kit::kHealthNote, b.cap = NULL;
    }
    // as tall as its text needs: one row each, more for a state or a reason that wraps beside the switch
    const float room = w - pad * 2 - (b.sw ? px(84, scale) + px(18, scale) : 0), head_step = roundf(hs * 1.15f);
    const bool head_two = f->CalcTextSizeA(hs, FLT_MAX, 0, b.head).x > room;
    const float head_h = head_two ? hs + head_step : hs;
    float h = px(82, scale), line_h = 0;
    if (b.line[0]) {
        const float text_w = room - (b.cap ? look::cap_width(b.cap, scale * 0.85f, b.cap[1] == 0) + px(6, scale) : 0);
        line_h = f->CalcTextSizeA(ls, FLT_MAX, text_w, b.line).y;
        if (line_h <= ls * 1.5f && !head_two) line_h = 0;
    }
    if (head_two || line_h > 0) h = fmaxf(h, head_h + line_h + px(34, scale));
    const ImVec2 a = ImGui::GetCursorScreenPos(), e(a.x + w, a.y + h);
    dl->AddRectFilled(a, e, kBarFill);
    dl->AddRect(a, e, kBarRim);
    const float cy = (a.y + e.y) * 0.5f, right = e.x - pad;
    float x = a.x + pad;
    if (b.sw) {
        if (draw_switch(dl, ImVec2(x, cy - px(17, scale)), b, scale) && toggle) toggle(row);
        x += px(84, scale) + px(18, scale);
    }
    dl->PushClipRect(a, ImVec2(right, e.y), true);
    const float top = roundf(cy - (head_h + (line_h > 0 ? px(6, scale) + line_h : 0)) * 0.5f);   // several rows: all of them centered together
    const float hy = head_two || line_h > 0 ? top : b.line[0] ? cy - hs - px(1, scale) : cy - hs * 0.5f;
    if (head_two) kit::fit_text2(dl, f, hs, ImVec2(x, hy), head_step, b.head_col, b.head, right - x);
    else kit::fit_text(dl, f, hs, ImVec2(x, hy), b.head_col, b.head, right - x);
    if (b.line[0]) {
        float lx = x;
        const float ly = line_h > 0 ? top + head_h + px(6, scale) : cy + px(5, scale);
        if (b.cap) lx += look::cap(dl, lx, ly + ls * 0.55f, b.cap, scale * 0.85f, b.cap[1] == 0) + px(6, scale);   // "X turns it on": the cap the player presses
        dl->AddText(f, ls, ImVec2(lx, ly), b.line_col, b.line, NULL, right - lx);
    }
    dl->PopClipRect();
    ImGui::SetCursorScreenPos(a);
    ImGui::Dummy(ImVec2(w, h));
}

// ---- the head: name, the author's byline, tagline; the chips

// How many rows of the catalog this author made (the grid's Author filter counts the same way).
static int author_mods(const char *author) {
    int n = 0;
    for (int i = 0; author[0] && i < cat_count(); i++) n += cat_same_author(cat_row(i)->author, author);
    return n;
}

static void head(const CatRow *r, float scale) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float ns = roundf(F * 1.55f), ts = roundf(F * 0.9f);
    const float bs = r->author[0] ? roundf(F * 1.05f) : 0, bh = r->author[0] ? roundf(F * 1.45f) : 0;   // the byline
    const float by = a.y + ns + px(4, scale), ty = by + bh + (bh ? px(2, scale) : 0);
    dl->PushClipRect(a, ImVec2(a.x + w, ty + ts + px(6, scale)), true);
    dl->AddText(ImGui::GetFont(), ns, a, look::kText, r->name);
    const float edge = a.x + w;
    if (r->author[0]) {   // the author, a size below the name: a monogram, the name in the accent, how many mods they have
        const float d = bh - px(4, scale), cy = by + bh * 0.5f;
        monogram(dl, ImVec2(a.x + d * 0.5f, cy), d, r->author, scale);
        float x = a.x + d + px(10, scale);
        const ImVec2 az = ImGui::GetFont()->CalcTextSizeA(bs, FLT_MAX, 0, r->author);
        kit::fit_text(dl, ImGui::GetFont(), bs, ImVec2(x, roundf(cy - az.y * 0.5f)), look::kLabel, r->author, edge - x);
        x = fminf(x + az.x, edge);
        const int n = author_mods(r->author);
        if (n > 1) {
            char t[96], c[80];
            snprintf(c, sizeof c, menu_text(ui_plural_id(menu_lang(), n, UI_CAT_P_AUTHOR_MODS_ONE, UI_CAT_P_AUTHOR_MODS)), n);
            snprintf(t, sizeof t, "  ·  %s", c);
            const float cs = roundf(F * 0.82f);
            const ImVec2 cz = ImGui::GetFont()->CalcTextSizeA(cs, FLT_MAX, 0, t);
            if (x + cz.x <= edge) dl->AddText(ImGui::GetFont(), cs, ImVec2(x, roundf(cy - cz.y * 0.5f)), kit::kDim, t), x += cz.x;
            // the mouse: the byline is More by (the pad's View, the keyboard's M)
            const ImVec2 back = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(a.x, by));
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            if (ImGui::InvisibleButton("##more_by", ImVec2(fmaxf(1.0f, x - a.x), bh))) catalog_window_more_by(r->author);
            ImGui::PopItemFlag();
            if (ImGui::IsItemHovered()) dl->AddLine(ImVec2(a.x + d + px(10, scale), by + bh - px(3, scale)), ImVec2(x, by + bh - px(3, scale)), look::kLabel, px(1, scale));
            ImGui::SetCursorScreenPos(back);
        }
    }
    dl->AddText(ImGui::GetFont(), ts, ImVec2(a.x, ty), kTagline, r->tagline);
    dl->PopClipRect();
    ImGui::Dummy(ImVec2(w, ty - a.y + ts + px(14, scale)));
}

static void chips(const CatRow *r, float scale) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    char text[8 + CAT_CATEGORY_COUNT][96];
    ImU32 col[8 + CAT_CATEGORY_COUNT] = {0};
    int nb = 0;
    CatCategory cats[CAT_CATEGORY_COUNT];   // every category the mod lists, the primary one first
    for (int k = 0, nc = cat_row_categories(r, cats); k < nc; k++)
        snprintf(text[nb++], 96, "%s", menu_text((UiTextId)(UI_CAT_CATEGORY_OTHER + cats[k])));
    if (r->version[0]) snprintf(text[nb++], 96, menu_text(UI_CAT_PAGE_VERSION), r->version);
    if (r->flags & CAT_F_BUILTIN) snprintf(text[nb++], 96, "%s", menu_text(UI_CAT_BADGE_BUILTIN));
    else if (r->source == CAT_SRC_NEXUS || r->source == CAT_SRC_GAMEBANANA) snprintf(text[nb++], 96, menu_text(UI_CAT_LIBRARY_BADGE_SOURCE), cat_source_name(r->source));
    else snprintf(text[nb++], 96, "%s", r->source == CAT_SRC_LIBRARY ? menu_text(UI_CAT_LIBRARY_BADGE_LIBRARY) : cat_source_name(r->source));
    if (r->saves_safe) col[nb] = kit::kHealthOk, snprintf(text[nb++], 96, "%s", menu_text(UI_CAT_BADGE_SAVE_SAFE));
    if (r->flags & CAT_F_LIBRARY) snprintf(text[nb++], 96, "%s", menu_text(UI_CAT_BADGE_LIBRARY));
    if (g_mark) col[nb] = g_mark & CAT_F_NEW ? kit::kHealthBlocked : kit::kMakerOurs, snprintf(text[nb++], 96, "%s", menu_text(g_mark & CAT_F_NEW ? UI_CAT_NEW : UI_CAT_UPDATED));
    ImGui::Dummy(ImVec2(0, px(10, scale)));
    const ImVec2 o = ImGui::GetCursorScreenPos();
    const float right = o.x + ImGui::GetContentRegionAvail().x, bfs = ImGui::GetFontSize() * 0.72f, line = bfs + px(12, scale);
    float x = o.x, y = o.y;
    for (int i = 0; i < nb; i++) {
        const float bw = ImGui::GetFont()->CalcTextSizeA(bfs, FLT_MAX, 0, text[i]).x + px(12, scale);
        if (x > o.x && x + bw > right) x = o.x, y += line;
        x += kit::badge(dl, ImVec2(x, y), text[i], scale, col[i]) + px(5, scale);
    }
    ImGui::Dummy(ImVec2(0, y - o.y + line));
}

// The tabs under the chips: the chosen one's words white over a darker plate with the cyan line; Versions with a dot while
// the changelog changed since the player last read it.
static void tab_to(const CatRow *r, int tab) {
    g_tab = tab, g_stop = STOP_NONE, g_head_y = -1;
    rt_log("catalog: page %s tab %d", r->id, g_tab);
}

static void page_tabs(const CatRow *r, bool dot, float scale) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, F = ImGui::GetFontSize(), h = roundf(F * 2.0f), padx = px(24, scale);
    const ImVec2 o = ImGui::GetCursorScreenPos();
    char names[PAGE_TABS][64];
    snprintf(names[TAB_OVERVIEW], 64, "%s", menu_text(UI_CAT_P_TAB_OVERVIEW));
    snprintf(names[TAB_CHANGELOG], 64, "%s", menu_text(UI_CAT_P_TAB_CHANGELOG));
    snprintf(names[TAB_CREDITS], 64, "%s", menu_text(UI_CAT_P_TAB_CREDITS));
    dl->AddRectFilled(ImVec2(o.x, o.y + h - px(2, scale)), ImVec2(o.x + w, o.y + h), kRuleDim);
    float x = o.x;
    for (int i = 0; i < PAGE_TABS; i++) {
        const float tw = ImGui::CalcTextSize(names[i]).x + padx * 2 + (i == TAB_CHANGELOG && dot ? px(14, scale) : 0);
        ImGui::SetCursorScreenPos(ImVec2(x, o.y));
        ImGui::PushID(i);
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
        if (ImGui::InvisibleButton("##ptab", ImVec2(tw, h)) && g_tab != i) g_at = AT_BODY, g_right = false, tab_to(r, i);
        ImGui::PopItemFlag();
        const bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        const bool on = g_tab == i;
        if (on && g_at == AT_TABS) {   // the cursor on it, as on the menu's own tabs (ui/menu.cpp tab_band): slanted, so nothing square under it
            const float s = px(12, scale);
            look::slant(dl, ImVec2(x, o.y), ImVec2(x + tw, o.y + h), s, look::kTabOn);
            look::slant_rim(dl, ImVec2(x, o.y), ImVec2(x + tw, o.y + h), s, look::kRim, fmaxf(px(2, scale), 1.5f));
        } else if (on) {
            dl->AddRectFilled(ImVec2(x, o.y), ImVec2(x + tw, o.y + h), IM_COL32(20, 35, 44, 255));
            dl->AddRectFilled(ImVec2(x, o.y + h - px(3, scale)), ImVec2(x + tw, o.y + h), kTabLine);
        } else if (hov) {
            dl->AddRectFilled(ImVec2(x, o.y), ImVec2(x + tw, o.y + h - px(2, scale)), look::kPlateHover);
        }
        const ImVec2 ts = ImGui::CalcTextSize(names[i]);
        dl->AddText(ImVec2(x + padx, roundf(o.y + (h - ts.y) * 0.5f)), on ? look::kText : kTagline, names[i]);
        if (i == TAB_CHANGELOG && dot) dl->AddCircleFilled(ImVec2(x + padx + ts.x + px(9, scale), o.y + h * 0.36f), px(4, scale), kit::kHealthNote, 12);
        x += tw;
    }
    ImGui::SetCursorScreenPos(ImVec2(o.x, o.y + h));
    ImGui::Dummy(ImVec2(w, px(12, scale)));
}

// ---- the tabs' bodies

// The scrolling body of a document tab: the left stick scrolls it by how far it is pushed, PgUp / PgDn too; a section jump eases there.
void catpage::body_scroll(float step_h) {
    ImGuiIO &io = ImGui::GetIO();
    static float rest;   // Dear ImGui scrolls by whole pixels: what a slow push has moved so far
    float sx, sy;
    menu_left_stick(&sx, &sy);
    if (sy != 0 && fabsf(sy) >= fabsf(sx) && g_at == AT_BODY && !g_right && !popup_open()) {
        rest -= sy * io.DeltaTime * 1400.0f;
        const float by = truncf(rest);
        rest -= by;
        if (by != 0) ImGui::SetScrollY(ImGui::GetScrollY() + by), g_scroll_to = -1, g_stop = STOP_NONE;
    } else rest = 0;
    if (!popup_open()) {
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown, true)) ImGui::SetScrollY(ImGui::GetScrollY() + step_h * 0.85f), g_scroll_to = -1, g_stop = STOP_NONE;
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp, true)) ImGui::SetScrollY(ImGui::GetScrollY() - step_h * 0.85f), g_scroll_to = -1, g_stop = STOP_NONE;
    }
    if (io.MouseWheel != 0) g_scroll_to = -1, g_stop = STOP_NONE;
    if (g_scroll_to >= 0) {   // ease to the section, a pixel a frame at least: Dear ImGui would round less away, and it would never arrive
        const float now = ImGui::GetScrollY(), left = fminf(g_scroll_to, ImGui::GetScrollMaxY()) - now, by = left * fminf(1.0f, io.DeltaTime * 14.0f);
        if (fabsf(left) <= 1.0f) ImGui::SetScrollY(now + left), g_scroll_to = -1;
        else ImGui::SetScrollY(now + (fabsf(by) < 1.0f ? (left > 0 ? 1.0f : -1.0f) : by));
    }
}

// UP / DOWN on a tab: to the heading or the stop (g_stops: what A can take) before or after, else a step of the page; UP
// at the top to the tabs. The left stick, which the menu turns into the D-pad, has scrolled the text already (body_scroll):
// of it only a new push UP at the top counts here.
void catpage::section_keys(float view, const Head *heads, int n, float top) {
    if (g_right || g_at != AT_BODY || popup_open()) return;
    const float most = ImGui::GetScrollMaxY(), now = fminf(g_scroll_to >= 0 ? g_scroll_to : ImGui::GetScrollY(), most), F = ImGui::GetFontSize();
    const Stop *at = NULL;
    for (const Stop &s : g_stops)
        if (s.id == g_stop) at = &s;
    if (!at) g_stop = STOP_NONE;
    const auto stop_at = [&](const Stop &s) {
        g_stop = s.id, g_head_y = -1;
        if (s.y - F * 2.5f < now) g_scroll_to = fmaxf(0.0f, s.y - F * 2.5f);
        else if (s.y + s.h + F > now + view) g_scroll_to = s.y + s.h + F - view;
    };
    if (g_moved == ImGui::GetFrameCount()) return;   // the press that came here
    const int dir = pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow, true) ? 1 : pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow, true) ? -1 : 0;
    if (!dir) return;
    float sx, sy;
    const bool stick = menu_left_stick(&sx, &sy) != 0;
    if (g_head_y >= 0 && fabsf(now - fminf(g_head_y, most)) > 2) g_head_y = -1;   // scrolled away since
    const float from = at ? at->y : g_head_y >= 0 ? g_head_y : now - 1;
    const Stop *stop = NULL;   // the next one that way
    for (const Stop &s : g_stops)
        if (dir > 0 ? s.y > from + 1 && (!stop || s.y < stop->y) : s.y < from - 1 && (!stop || s.y > stop->y)) stop = &s;
    float head = -1, over = -1;   // the next heading that way; the one the cursor stands under
    for (int i = 0; i < n; i++) {
        if (heads[i].level > 1 && n > 3) continue;   // long ones jump by # and ## sections
        const float y = fmaxf(0.0f, top + heads[i].y - 4);
        if (dir > 0 && head < 0 && y > fmaxf(from, now) + 2 && fminf(y, most) > now + 2) head = y;
        if (dir < 0 && y < fminf(from, now) - 2) head = y;
        if (y < from) over = y;
    }
    if (dir < 0 && now <= 2 && (stick || (!stop && !(at && over >= 0)))) {   // nothing above: a new press goes to the tabs
        if (pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow)) cursor_to(AT_TABS);
        return;
    }
    if (stick) return;
    const bool near = stop && (dir > 0 ? stop->y < now + view : stop->y + stop->h > now - view);
    if (dir < 0 && at && over >= now - 2 && !(stop && stop->y > over)) {   // from the first stop under a heading that is in view
        g_stop = STOP_NONE;
        return;
    }
    if (near && (head < 0 || (dir > 0 ? stop->y < head : stop->y > head))) return stop_at(*stop);
    if (at && dir > 0 && head < 0 && now >= most - 2) return;   // the last one: the cursor stays
    g_stop = STOP_NONE, g_head_y = head;
    if (head >= 0) g_scroll_to = head;
    else if (dir < 0 && n) g_scroll_to = 0;
    else g_scroll_to = fmaxf(0.0f, now + dir * view * 0.4f);
}

// A heading of the Overview over the card's own points and tiles: as a README's ## heads (b_header), which stand above them on the same tab.
static void overview_head(const char *t, int hue, float w, float scale) {
    char title[128];
    snprintf(title, sizeof title, "%s", t);
    const float h = hue >= 0 ? b_header(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), w, title, hue, scale) : 0;
    if (h > 0) ImGui::Dummy(ImVec2(w, h));
    else heading(t, scale);
}

void catpage::overview_card(const CatRow *r, float scale, bool keys) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = ImGui::GetFont();
    const float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x - px(14, scale);
    if (keys) section_keys(ImGui::GetWindowHeight());
    if (r->point_count) {
        overview_head(menu_text(UI_CAT_PAGE_WHAT_IT_DOES), r->hue, w, scale);
        for (int i = 0; i < r->point_count; i++) {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            dl->AddCircleFilled(ImVec2(p.x + px(8, scale), p.y + F * 0.55f), px(3, scale), kBodyText, 12);
            ImGui::SetCursorScreenPos(ImVec2(p.x + px(22, scale), p.y));
            wrapped(r->points[i], kBodyText);
            ImGui::Dummy(ImVec2(0, px(3, scale)));
        }
    }
    struct Tile { UiTextId title; char text[160]; } tiles[8];
    int nt = 0;
    // a built-in part that ships no game files (live, mod_catalog_source.c) is a feature of the runtime too
    const bool files = (r->flags & CAT_F_DATA) && !((r->flags & CAT_F_BUILTIN) && r->applies < CAT_APPLIES_RESTART);
    if ((r->flags & CAT_F_DATA) && !files) tiles[nt].title = UI_CAT_PAGE_ADDS_FEATURE, snprintf(tiles[nt++].text, 160, "%s", menu_text(UI_CAT_PAGE_ADDS_FEATURE_TEXT));
    if (r->flags & CAT_F_TUTORIAL) tiles[nt].title = UI_CAT_PAGE_ADDS_TUTORIAL, snprintf(tiles[nt++].text, 160, "%s", menu_text(UI_CAT_PAGE_ADDS_TUTORIAL_TEXT));
    if (r->flags & CAT_F_LUA) tiles[nt].title = UI_CAT_PAGE_ADDS_SCRIPT, snprintf(tiles[nt++].text, 160, "%s", menu_text(UI_CAT_PAGE_ADDS_SCRIPT_TEXT));
    if (files && !(r->flags & CAT_F_NO_FILES)) {
        tiles[nt].title = UI_CAT_PAGE_ADDS_FILES;
        if (r->load_rank) snprintf(tiles[nt++].text, 160, menu_text(UI_CAT_PAGE_ADDS_FILES_RANK), r->load_rank);
        else snprintf(tiles[nt++].text, 160, "%s", menu_text(UI_CAT_PAGE_ADDS_FILES_TEXT));
    }
    if (r->parts) tiles[nt].title = UI_CAT_PAGE_ADDS_PARTS, snprintf(tiles[nt++].text, 160, menu_text(ui_plural_id(menu_lang(), r->parts, UI_CAT_PAGE_ADDS_PARTS_ONE, UI_CAT_PAGE_ADDS_PARTS_TEXT)), r->parts);
    if (r->flags & CAT_F_LIBRARY) tiles[nt].title = UI_CAT_BADGE_LIBRARY, snprintf(tiles[nt++].text, 160, "%s", menu_text(UI_CAT_PAGE_ADDS_LIBRARY_TEXT));
    if (!nt || (nt == 1 && tiles[0].title == UI_CAT_PAGE_ADDS_FEATURE)) return;   // that it is included is said by its chip and the bar
    if (r->point_count) ImGui::Dummy(ImVec2(0, px(10, scale)));
    overview_head(menu_text(UI_CAT_PAGE_ADDS), r->hue, w, scale);
    const float gap = px(6, scale), cw = floorf((w - gap) * 0.5f), pad = px(9, scale);
    for (int i = 0; i < nt; i += 2) {   // a line of two: as tall as the taller
        float hh = 0;
        for (int k = i; k < i + 2 && k < nt; k++)
            hh = fmaxf(hh, F * 0.8f + px(4, scale) + f->CalcTextSizeA(F * 0.85f, FLT_MAX, cw - pad * 2, tiles[k].text).y);
        const ImVec2 o = ImGui::GetCursorScreenPos();
        for (int k = i; k < i + 2 && k < nt; k++) {
            const ImVec2 a(o.x + (k - i) * (cw + gap), o.y), b(a.x + cw, a.y + hh + pad * 2);
            dl->AddRectFilled(a, b, IM_COL32(22, 27, 39, 255));
            dl->AddText(f, F * 0.8f, ImVec2(a.x + pad, a.y + pad), look::kLabel, menu_text(tiles[k].title));
            dl->AddText(f, F * 0.85f, ImVec2(a.x + pad, a.y + pad + F * 0.8f + px(4, scale)), look::kText, tiles[k].text, NULL, cw - pad * 2);
        }
        ImGui::Dummy(ImVec2(w, hh + pad * 2 + gap));
    }
}

// What the pill beside the version that is here says: in use, in use from the next start, or only installed.
UiTextId catpage::version_pill(const CatRow *r) {
    if (r->flags & CAT_F_AVAILABLE) return UI_CAT_P_NOT_INSTALLED;
    if (!r->on == !switch_waits(r)) return UI_CAT_FILE_INSTALLED;   // off, or on from the next start or load: not in use now
    return UI_CAT_P_ACTIVE_PILL;
}
ImU32 catpage::pill_plate(UiTextId pill) {
    return pill == UI_CAT_P_ACTIVE_PILL ? IM_COL32(29, 107, 90, 255) : IM_COL32(58, 70, 86, 255);
}

// The version that is on this PC, and whether it is in use.
static void version_row(const CatRow *r, float scale) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImFont *f = ImGui::GetFont();
    const float F = ImGui::GetFontSize(), w = ImGui::GetContentRegionAvail().x - px(14, scale), pad = px(15, scale), h = px(46, scale), ps = roundf(F * 0.7f);
    if (!(r->flags & CAT_F_AVAILABLE)) heading(menu_text(UI_CAT_BACK_HEAD), scale);
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    const float cy = (a.y + b.y) * 0.5f;
    const UiTextId pill = version_pill(r);
    char t[CAT_NAME + CAT_VERSION];
    if (r->version[0]) snprintf(t, sizeof t, menu_text(UI_CAT_PAGE_VERSION), r->version);
    else snprintf(t, sizeof t, "%s", r->name);   // it names no version
    const float pw = f->CalcTextSizeA(ps, FLT_MAX, 0, menu_text(pill)).x + px(14, scale), tw = fminf(ImGui::CalcTextSize(t).x, w - pad * 2 - px(12, scale) - pw);
    dl->AddRectFilled(a, b, look::kPlate);
    kit::fit_text(dl, f, F, ImVec2(a.x + pad, roundf(cy - F * 0.5f)), look::kText, t, tw + 1);
    const float x = a.x + pad + tw + px(12, scale), pt = roundf(cy - ps * 0.5f);
    dl->AddRectFilled(ImVec2(x, pt - px(3, scale)), ImVec2(x + pw, pt + ps + px(3, scale)), pill_plate(pill), 3.0f);
    dl->AddText(f, ps, ImVec2(x + px(7, scale), pt), look::kText, menu_text(pill));
    ImGui::Dummy(ImVec2(w, h));
}

// Versions: the changelog, which marks the version that is here; one that doesn't name it, or none, has it said above.
static void versions_body(const CatRow *r, float scale) {
    if (catalog_readme_version_head() < 0) {
        version_row(r, scale);
        ImGui::Dummy(ImVec2(0, px(10, scale)));
    }
    if (catalog_readme_changelog(scale)) return;
    section_keys(ImGui::GetWindowHeight());
    ImGui::Dummy(ImVec2(0, px(6, scale)));
    wrapped(menu_text((r->flags & CAT_F_AVAILABLE) ? UI_CAT_P_CHANGELOG_AVAIL : UI_CAT_P_NO_CHANGELOG), kSub);
}

// A group of names under a heading, with its line.
static void credit_block(const char *title, const char *names, const char *line, float scale) {
    heading(title, scale);
    if (names && names[0]) wrapped(names, look::kText);
    if (line && line[0]) wrapped(line, kSub);
}

static void credits_body(const CatRow *r, float scale) {
    section_keys(ImGui::GetWindowHeight());
    char names[CAT_CREDIT_NAMES * (CAT_AUTHOR + 2)] = "";   // all of them, and ", " between two
    if (r->author[0]) {
        credit_block(menu_text(UI_CAT_P_MADE_BY), r->author, NULL, scale);
    } else if (!g_info.credits.count) {
        wrapped(menu_text(UI_CAT_P_NO_AUTHOR), kSub);   // nobody named at all: a line, so the tab isn't blank
    }
    static const UiTextId kGroup[] = {UI_TEXT_COUNT, UI_CAT_P_CREDIT_TESTERS, UI_CAT_P_CREDIT_INSPIRATION, UI_CAT_P_CREDIT_THANKS,
                                      UI_CAT_P_CREDIT_TRANSLATION, UI_CAT_P_CREDIT_ART, UI_CAT_P_CREDIT_CODE};
    for (int i = 0; i < g_info.credits.count; i++) {
        const CatCreditGroup &g = g_info.credits.groups[i];
        names[0] = 0;
        for (int k = 0; k < g.name_count; k++) {
            const size_t n = strlen(names);
            snprintf(names + n, sizeof names - n, "%s%s", k ? ", " : "", g.names[k]);
        }
        credit_block(g.kind ? menu_text(kGroup[g.kind]) : g.group, names, g.line, scale);
    }
    // the links: the guide, the source, support, the mod's page in the library, the video
    if (r->link_docs[0] || r->link_source[0] || r->link_support[0] || r->homepage[0] || r->link_video[0]) {
        heading(menu_text(UI_CAT_PAGE_LINKS), scale);
        char t[CAT_LINK + 64];
        const struct { const char *url; UiTextId what; } kLinks[] = {
            {r->link_docs, UI_CAT_PAGE_LINK_DOCS}, {r->link_source, UI_CAT_PAGE_LINK_SOURCE}, {r->link_support, UI_CAT_PAGE_LINK_SUPPORT},
            {r->homepage, UI_CAT_LIBRARY_HOMEPAGE}, {r->link_video, UI_CAT_MEDIA_VIDEO}};
        for (const auto &l : kLinks) {
            if (!l.url[0]) continue;
            snprintf(t, sizeof t, menu_text(l.what), l.url);
            wrapped(t, kit::kDim);
        }
    }
}

// The right stick's keys count from past the menu's dead zone (menu.cpp pad_events): the value for a push of the stick.
static constexpr float stick_at(float push) { return (push - 0.2f) / 0.8f; }

// The right stick's step through the pictures: one per push, then slowly while it is held. Asked once a frame.
static int stick_step(void) {
    static int held;
    static double next;
    const auto v = [](ImGuiKey k) { return ImGui::GetKeyData(k)->AnalogValue; };
    const float x = v(ImGuiKey_GamepadRStickRight) - v(ImGuiKey_GamepadRStickLeft), y = v(ImGuiKey_GamepadRStickDown) - v(ImGuiKey_GamepadRStickUp);
    const double now = ImGui::GetTime();
    if (held && x * held < stick_at(0.35f)) held = 0;
    const int dir = fabsf(x) > stick_at(0.5f) && fabsf(x) > fabsf(y) ? (x > 0 ? 1 : -1) : 0;
    if (!dir || (dir == held && now < next)) return 0;
    next = now + (dir == held ? 0.45 : 0.7), held = dir;
    return dir;
}
// The right stick pressed; both sticks together are the performance overlay's (input_map.c input_overlay_gate).
static bool stick_pressed(void) { return ImGui::IsKeyPressed(ImGuiKey_GamepadR3, false) && !ImGui::IsKeyDown(ImGuiKey_GamepadL3); }

static void full_screen(int row, const CatRow *r, float scale, kit::CardCover (*cover_of)(const CatRow *)) {
    if (g_full_ask) ImGui::OpenPopup("##cat_full"), g_full_ask = false;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.02f, 0.03f, 0.045f, 0.97f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    const bool open = ImGui::BeginPopup("##cat_full", ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (!open) return;
    const int n = 1 + r->shot_count;   // pictures only (the video's slot has none)
    if (g_shot >= n) g_shot = 0;
    if (const int step = stick_step()) g_shot = (g_shot + step + n) % n;
    if (pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true) || pressed(ImGuiKey_GamepadR2, ImGuiKey_C)) g_shot = (g_shot + 1) % n;
    if (pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true) || pressed(ImGuiKey_GamepadL2, ImGuiKey_Z)) g_shot = (g_shot + n - 1) % n;
    ImDrawList *dl = ImGui::GetWindowDrawList();
    const float F = ImGui::GetFontSize(), foot = F * 3.2f;
    const float W = vp->Size.x - px(80, scale), H = vp->Size.y - foot - px(60, scale);
    const float pw = fminf(W, H * 16.0f / 9.0f), ph = roundf(pw * 9.0f / 16.0f);
    const ImVec2 a(roundf(vp->Pos.x + (vp->Size.x - pw) * 0.5f), vp->Pos.y + px(30, scale)), b(a.x + pw, a.y + ph);
    draw_picture(dl, r, picture(row, r, g_shot, cover_of), a, b, (int)(r->added + 7u * (unsigned)r->id[0]) + g_shot);
    char t[CAT_LINE + 64];
    if (g_shot >= 1 && r->shot_caption[g_shot - 1][0]) snprintf(t, sizeof t, menu_text(UI_CAT_P_PIC_OF_CAP), g_shot + 1, n, r->shot_caption[g_shot - 1]);
    else snprintf(t, sizeof t, menu_text(UI_CAT_P_PIC_OF), g_shot + 1, n);
    dl->AddText(ImVec2(a.x, b.y + px(12, scale)), kSub, t);
    // the hints: pictures, close
    float x = a.x;
    const float cy = vp->Pos.y + vp->Size.y - foot * 0.5f;
    const char *hint[][3] = {{g_pad ? "RS" : "Left/Right", "", menu_text(UI_CAT_MEDIA_HINT_PICTURES)}, {g_pad ? "B" : "Esc", "", menu_text(UI_CAT_P_HINT_CLOSE)}};
    for (auto &h : hint) {
        x += look::cap(dl, x, cy, h[0], scale, g_pad && !h[0][1]) + px(7, scale);
        const ImVec2 ts = ImGui::CalcTextSize(h[2]);
        dl->AddText(ImVec2(x, roundf(cy - ts.y * 0.5f)), look::kText, h[2]);
        x += ts.x + px(22, scale);
    }
    if (!ImGui::IsWindowAppearing() &&   // the press that opened it is not the one that closes it
        (pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape) || pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter) || stick_pressed() || ImGui::IsMouseClicked(ImGuiMouseButton_Left))) {
        ImGui::CloseCurrentPopup();
        g_took_back = ImGui::GetFrameCount();
    }
    ImGui::EndPopup();
}

// ---- "Show me how"

static bool has_tutorial(const CatRow *r) { return (r->flags & CAT_F_TUTORIAL) && !(r->flags & CAT_F_AVAILABLE); }
static void show_me(const CatRow *r) {
    if (has_tutorial(r) && !catalog_tutorial_open(g_row, r)) catalog_page_note(menu_text(UI_CAT_PAGE_TUT_UNREADABLE));
}

// ---- keys the page takes itself (the window's are LB / RB and B; X, Y and the rest are here)

// The cursor on the tabs or on the action bar's switch: the page's own (g_at).
static void cursor_keys(int row, const CatRow *r, void (*toggle)(int)) {
    const bool left = pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true), right = pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true);
    const bool up = pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow), down = pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow);
    const bool bar = has_switch(r);
    if (g_at == AT_BAR && !bar) g_at = AT_TABS;   // what it was on has gone
    if (g_at == AT_TABS) {
        const int to = g_tab + (right ? 1 : 0) - (left ? 1 : 0);
        if (to != g_tab && to >= 0 && to < PAGE_TABS) tab_to(r, to);
        else if (down) cursor_to(AT_BODY);
        else if (up && bar) cursor_to(AT_BAR);
        return;
    }
    if (down) cursor_to(AT_TABS);
    else if (pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter) && toggle) toggle(row);
}

static void page_keys(int row, const CatRow *r, void (*toggle)(int)) {
    g_link_hit = -1;
    if (popup_open()) {
        g_boxed = true;
        return;
    }
    const bool closed = g_boxed;   // a box of the page was up in the last frame
    if (g_boxed) ImGui::SetNavCursorVisible(g_cursor_was);
    g_boxed = false, g_cursor_was = GImGui->NavCursorVisible;
    if (closed && pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape)) {   // Dear ImGui shut it before this frame: the press was the box's
        g_took_back = ImGui::GetFrameCount();
        return;
    }
    if (ImGui::GetIO().WantTextInput) return;
    // the right stick is the right pane's from anywhere: the pictures here, its scroll in right_pane
    if (const int step = stick_step()) {
        const int to = g_shot + step;
        if (to >= 0 && to < gallery_slots(r)) g_shot = to;
        g_pane_top = true;
    }
    if (stick_pressed() && !video_slot(r, g_shot)) g_full_ask = true;
    // X turns the mod on or off from anywhere on the page (one that can't turn on: the window says why)
    if ((ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false) || (ImGui::IsKeyPressed(ImGuiKey_Space, false) && !ImGui::GetIO().KeyCtrl)) &&
        toggle && !(r->flags & CAT_F_AVAILABLE)) toggle(row);
    // LT / RT: the tabs
    const int tab = pressed(ImGuiKey_GamepadR2, ImGuiKey_C) ? 1 : pressed(ImGuiKey_GamepadL2, ImGuiKey_Z) ? -1 : 0;
    if (tab) {
        if (g_at == AT_BAR) g_at = AT_BODY;
        tab_to(r, (g_tab + tab + PAGE_TABS) % PAGE_TABS);
    }
    // View (M): More by, the grid with only this author's mods
    if (pressed(ImGuiKey_GamepadBack, ImGuiKey_M) && author_mods(r->author) > 1) {
        catalog_window_more_by(r->author);
        return;
    }
    // Y is the page's (catalog_page_draw): asked for as its owner
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft, ImGuiInputFlags_None, g_owner_id) || (ImGui::IsKeyPressed(ImGuiKey_H, false) && !ImGui::GetIO().KeyCtrl)) show_me(r);
    if (above_page() && ImGui::GetFrameCount() - g_moved > 2) {   // the keys are its own; DOWN comes back
        if (pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow)) cursor_to(has_switch(r) ? AT_BAR : AT_TABS);
        return;
    }
    if (GImGui->NavCursorVisible) ImGui::SetNavCursorVisible(false);
    if (g_at != AT_BODY) return cursor_keys(row, r, toggle);
    if (!g_right) {
        if (g_stop >= 0 && pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter)) {   // the works-with card under the cursor
            const int to = catalog_readme_partner(g_stop, g_tab == TAB_CHANGELOG);
            if (to >= 0) catalog_page_open(to);
        } else if (pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow)) g_right = true, g_right_item = 0;
        return;
    }
    // the right pane: LEFT / RIGHT the pictures (LEFT on the first: back), UP / DOWN its items, A takes one, B back
    const bool take = pressed(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter);
    if (g_right_item == 0) {
        if (pressed(ImGuiKey_GamepadDpadRight, ImGuiKey_RightArrow, true) && g_shot + 1 < gallery_slots(r)) g_shot++;
        if (pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow, true)) {
            if (g_shot > 0) g_shot--;
            else g_right = false;
        }
        if (take && !video_slot(r, g_shot)) g_full_ask = true;
    } else {
        if (pressed(ImGuiKey_GamepadDpadLeft, ImGuiKey_LeftArrow)) g_right = false;
        if (take) g_link_hit = g_right_item;
    }
    if (pressed(ImGuiKey_GamepadDpadDown, ImGuiKey_DownArrow, true) && g_right_item < g_right_links) g_right_item++;
    if (pressed(ImGuiKey_GamepadDpadUp, ImGuiKey_UpArrow, true) && g_right_item > 0) g_right_item--;
    if (pressed(ImGuiKey_GamepadFaceRight, ImGuiKey_Escape)) g_right = false, g_took_back = ImGui::GetFrameCount();
}

// ---- the page

// The right pane: the gallery, Compatibility, Performance. What doesn't fit scrolls (the right stick from anywhere on the page,
// the wheel) and leaves at the pane's edge bit by bit. The stick goes a row at a time, a row taller than PANE_STEP of the
// pane (the big picture) in several steps, and the pane eases there.
static void right_pane(int row, const CatRow *r, float scale, kit::CardCover (*cover_of)(const CatRow *)) {
    const float H = ImGui::GetWindowHeight(), sy = ImGui::GetScrollY();
    static int was_item = -1;
    static bool was_right;
    static int was_tab = -1;
    static char was_id[CAT_ID];
    static float pane_to = -1;   // where a step of the stick takes it, -1: it is there
    const float PANE_STEP = 0.4f;
    if ((g_right && g_right_item == 0 && (!was_right || was_item != 0)) || was_tab != g_tab || strcmp(was_id, r->id) || g_pane_top)
        ImGui::SetScrollY(0), pane_to = -1;   // back on the picture, another picture, another tab or another mod: the top, the big picture in view
    if (was_item != g_right_item || ImGui::GetIO().MouseWheel != 0) pane_to = -1;   // the cursor or the wheel moves it now
    g_pane_top = false, was_item = g_right_item, was_right = g_right, was_tab = g_tab;
    snprintf(was_id, sizeof was_id, "%s", r->id);
    // the right stick: a row down or up, repeating while held
    static double next_step;
    const float stick = ImGui::GetKeyData(ImGuiKey_GamepadRStickDown)->AnalogValue - ImGui::GetKeyData(ImGuiKey_GamepadRStickUp)->AnalogValue;
    const double now = ImGui::GetTime();
    const float side = ImGui::GetKeyData(ImGuiKey_GamepadRStickRight)->AnalogValue - ImGui::GetKeyData(ImGuiKey_GamepadRStickLeft)->AnalogValue;   // more: the pictures' (stick_step)
    if (fabsf(stick) > stick_at(0.4f) && fabsf(stick) > fabsf(side) && now >= next_step && !g_rows_prev.empty() && !popup_open()) {
        const float from = pane_to >= 0 ? pane_to : sy, most = H * PANE_STEP;
        float to = -1;
        if (stick > 0) {
            for (const RowSpan &s : g_rows_prev)
                if (s.top > from + 0.5f) { to = fminf(s.top, from + most); break; }
        } else if (from > 0) {
            to = 0;
            for (const RowSpan &s : g_rows_prev)
                if (s.top < from - 0.5f && s.top > g_rows_prev.front().top + 0.5f) to = s.top;
            to = fmaxf(to, from - most);
        }
        if (to >= 0) pane_to = fminf(to, ImGui::GetScrollMaxY());
        next_step = now + (next_step > now - 0.2 ? 0.12 : 0.3);
    } else if (fabsf(stick) <= stick_at(0.4f)) next_step = 0;
    if (pane_to >= 0) {   // ease there, a pixel a frame at least
        const float left = pane_to - sy, by = left * fminf(1.0f, ImGui::GetIO().DeltaTime * 18.0f);
        if (fabsf(left) <= 1.0f) ImGui::SetScrollY(pane_to), pane_to = -1;
        else ImGui::SetScrollY(sy + (fabsf(by) < 1.0f ? (left > 0 ? 1.0f : -1.0f) : by));
    }
    g_rows.clear();
    g_rec = true;
    gallery(row, r, scale, cover_of);
    ImGui::Dummy(ImVec2(0, px(6, scale)));
    compatibility(row, r, author_notes(scale), scale);
    performance(r, scale);
    g_rec = false;
    const float total = ImGui::GetCursorPosY();
    g_right_scrolls = total > H + 1.0f;
    g_rows_prev.swap(g_rows);
}

void catalog_page_draw(float scale, bool pad, float height, void (*toggle)(int row), kit::CardCover (*cover_of)(const CatRow *r)) {
    g_pad = pad;
    // the rows may have been built again: follow the mod by its id; gone (removed), back to the grid
    if (g_row < 0) return;
    const CatRow *r = cat_row(g_row);
    if (!r || strcmp(r->id, g_id)) {
        const int i = cat_find(g_id);
        if (i < 0) {
            catalog_page_close();
            return;
        }
        g_row = i, r = cat_row(i);
    }
    const int row = g_row;
    // here, not where it opens: the window has kept its list by now. Again when the rows change: an update may land while it is open
    if (g_opening) g_mark = r->flags & (CAT_F_NEW | CAT_F_UPDATED);
    if (g_opening || g_seen_gen != cat_generation()) cat_row_seen(row), g_seen_gen = cat_generation(), g_opening = false;
    g_owner_id = ImGui::GetID("##catalog_page_owner");
    g_page_top = ImGui::GetCursorScreenPos().y;
    ImGui::SetKeyOwner(ImGuiKey_GamepadFaceUp, g_owner_id);
    ImGui::SetKeyOwner(ImGuiKey_GamepadFaceLeft, g_owner_id, ImGuiInputFlags_LockUntilRelease);   // held, it is Dear ImGui's window list
    ImGui::SetKeyOwner(ImGuiKey_Space, g_owner_id);   // the keyboard's X (Space activates as Enter does)
    if (!popup_open()) keep_keys(r);
    page_keys(row, r, toggle);
    if (g_row != row || g_row < 0) return;   // More by closed it, or a card opened another (drawn next frame)
    info_of(row, r);
    catalog_readme_load(row, r);
    g_stops.clear();
    const bool dot = catalog_readme_dot() && g_tab != TAB_CHANGELOG;
    ImGui::BeginChild("##catalog_page", ImVec2(0, height), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
    const float w = ImGui::GetContentRegionAvail().x, gap = px(30, scale), lw = floorf((w - gap) * 0.56f);
    ImGui::BeginChild("##left", ImVec2(lw, 0), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
    head(r, scale);
    action_bar(row, r, scale, toggle);
    chips(r, scale);
    page_tabs(r, dot, scale);
    if (g_body_tab != g_tab) g_scroll_to = -1;
    ImGui::BeginChild("##tab_body", ImVec2(0, 0), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoNavInputs);
    if (g_body_tab != g_tab) ImGui::SetScrollY(0), g_body_tab = g_tab;
    body_scroll(ImGui::GetWindowHeight());
    switch (g_tab) {
    case TAB_OVERVIEW:
        if (!catalog_readme_overview(r, scale)) overview_card(r, scale);
        break;
    case TAB_CHANGELOG: versions_body(r, scale); break;
    default: credits_body(r, scale); break;
    }
    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::SameLine(0, gap);
    ImGui::BeginChild("##right", ImVec2(0, 0), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoNavInputs);
    right_pane(row, r, scale, cover_of);
    ImGui::EndChild();
    ImGui::EndChild();
    if (g_right_item > g_right_links) g_right_item = g_right_links;
    full_screen(row, r, scale, cover_of);
    if (catalog_tutorial_draw(scale, g_pad)) g_took_back = ImGui::GetFrameCount();
}

// The footer leaves out the later ones first when they don't fit, so the least needed stand last; Back always shows.
int catalog_page_hints(kit::Hint *out, int cap) {
    const CatRow *r = cat_row(g_row);
    if (!r) return 0;
    kit::Hint h[12];
    int n = 0;
    const bool pictures = gallery_slots(r) > 1, large = !video_slot(r, g_shot);
    const auto x_hint = [&]() {
        if (!(r->flags & CAT_F_AVAILABLE)) h[n++] = {"X", "Space", menu_text((r->flags & CAT_F_PARTS) ? UI_CAT_PN_HINT_WHOLE : UI_CAT_PAGE_HINT_ON_OFF)};
    };
    // the right stick's, from anywhere on the page: a pad's alone, as the keyboard goes into the pane for them (RIGHT)
    const auto pane_hints = [&]() {
        if (g_pad && pictures) h[n++] = {"RS", "", menu_text(UI_CAT_MEDIA_HINT_PICTURES)};
        else if (g_pad && g_right_scrolls) h[n++] = {"RS", "", menu_text(UI_CAT_P_HINT_SCROLL)};
        else if (!g_pad && g_at == AT_BODY) h[n++] = {"", "Right", menu_text(UI_CAT_MEDIA_HINT_PICTURES)};
        if (g_pad && large) h[n++] = {"R3", "", menu_text(UI_CAT_P_HINT_FULL)};
    };
    if (g_at != AT_BODY && !above_page()) {   // on the tabs, or on the action bar
        if (g_at == AT_TABS) {
            h[n++] = {"L/R", "Left/Right", menu_text(UI_CAT_P_HINT_TABS)};
            x_hint();
        } else {
            h[n++] = {"A", "Enter", menu_text((r->flags & CAT_F_PARTS) ? UI_CAT_PN_HINT_WHOLE : UI_CAT_PAGE_HINT_ON_OFF)};
            h[n++] = {"LT/RT", "Z/C", menu_text(UI_CAT_P_HINT_TABS)};
        }
        pane_hints();
    } else if (g_right) {   // the right pane's own
        if (pictures && !g_right_item) h[n++] = {"L/R", "Left/Right", menu_text(UI_CAT_MEDIA_HINT_PICTURES)};
        else if (pictures && g_pad) h[n++] = {"RS", "", menu_text(UI_CAT_MEDIA_HINT_PICTURES)};
        if (g_right_item && g_right_opens) h[n++] = {"A", "Enter", menu_text(UI_CAT_P_HINT_OPEN)};
        else if (!g_right_item && large) h[n++] = {"A", "Enter", menu_text(UI_CAT_P_HINT_FULL)};
        h[n++] = {"LT/RT", "Z/C", menu_text(UI_CAT_P_HINT_TABS)};
        x_hint();
        if (g_pad && g_right_item && large) h[n++] = {"R3", "", menu_text(UI_CAT_P_HINT_FULL)};
        if (g_right_scrolls) h[n++] = {"RS", "Wheel", menu_text(UI_CAT_P_HINT_SCROLL)};
    } else {
        if (g_stop >= 0) h[n++] = {"A", "Enter", menu_text(UI_CAT_P_HINT_OPEN)};
        x_hint();
        h[n++] = {"LT/RT", "Z/C", menu_text(UI_CAT_P_HINT_TABS)};
        if (has_tutorial(r)) h[n++] = {"Y", "H", menu_text(UI_CAT_PAGE_HINT_SHOW_ME)};
        pane_hints();
        h[n++] = {"LS", "PgUp/PgDn", menu_text(UI_CAT_P_HINT_SCROLL)};
        if (g_tab == TAB_OVERVIEW && catalog_readme_jumps()) h[n++] = {"UP/DOWN", "Up/Down", menu_text(UI_CAT_P_HINT_SECTIONS)};
        static char more_by[160];
        if (author_mods(r->author) > 1) {   // as long as the author's name, and a click on the byline does it too
            snprintf(more_by, sizeof more_by, menu_text(UI_CAT_P_HINT_MORE_BY), r->author);
            h[n++] = {"View", "M", more_by};
        }
    }
    h[n++] = {"B", "Esc", menu_text(UI_CAT_HINT_BACK)};   // LB / RB are in the strip over the page, with the mods they lead to
    if (n > cap) h[cap - 1] = h[n - 1], n = cap;
    for (int i = 0; i < n; i++) out[i] = h[i];
    return n;
}
