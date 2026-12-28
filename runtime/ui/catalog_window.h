// The mod catalog's window: one full-screen window over the game, opened from F1 > Mods, with a card for every mod in the mods
// folder and a page for each (ui/catalog_page.h). B (Esc) goes back to the F1 menu where it was. Also the banner on F1 > Mods that opens it, and the confirm for a mod
// whose switch changes other mods too. Menu thread only (ui/menu.cpp menu_overlay_frame).
#pragma once

// Opens the window, with no filter and no search. from: where it was opened, so B on a page opened from What's New or F1 > Game goes back there.
enum CatalogFrom { CATALOG_FROM_MODS = 0, CATALOG_FROM_NEWS, CATALOG_FROM_GAME };
void catalog_window_show(CatalogFrom from = CATALOG_FROM_MODS);
// What's New's button for a mod: opens the window on this mod's page, installed or not, on or off. B there closes the window, and
// what was under it shows again. False, and nothing opens, for an id the catalog doesn't list.
bool catalog_window_open_mod(const char *id);
// Whether the catalog lists the mod. The first call of a start has the mods read, which takes a moment: ask in each frame a button
// for the mod could show, and show it once this is true.
bool catalog_window_lists_mod(const char *id);
// The mod page's More by: back to the grid with every filter and the search cleared and only this author's mods.
void catalog_window_more_by(const char *author);
void catalog_window_hide(void);   // the menu closed: F1 opens on the F1 menu next time
// In the open menu's frame, before the F1 menu's own window: draws the catalog when it is shown and returns true (the
// F1 menu then draws nothing this frame); false when it is not shown.
bool catalog_window_draw(float scale);
// Before the menu looks whether a text entry is up (ui/menu.cpp): takes the answer of the catalog's own search entry
// (menu_text_begin, for a pad), which ends that entry.
void catalog_window_text_poll(void);
// The banner that opens the window, at the top of F1 > Mods (ui/mods_page.cpp mods_page). focus_first: the tab's first focus
// goes to it; returns true when it took it.
bool catalog_launch_pad(float scale, bool focus_first);
// On F1 > Game, where features that are mods now had their rows: a notice for each of these mods that is installed (ui/option_rows.h
// opt_moved), which opens its page. B on the page comes back to that row.
void catalog_moved_rows(const char *const *ids, int n);
