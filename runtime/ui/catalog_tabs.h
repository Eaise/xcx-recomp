// The mod catalog window's tabs that are lists of sets of mods (ui/catalog_window.cpp draws the window and calls these), and the small
// pieces such tabs share. The box they ask in is the kit's (ui/catalog_kit.h). Menu thread only.
#pragma once
#include "imgui.h"

extern "C" {
#include "mod_catalog.h"
}

// The Collections tab's body, drawn inside the window under the sub-tabs. foot: the height the footer takes at the bottom.
void collections_tab(float scale, bool pad, float foot);
// The word the footer shows beside A there; NULL while there is no collection.
const char *collections_tab_hint(void);
// The word for X there, NULL while X does nothing A doesn't do.
const char *collections_tab_hint_x(void);
// Lets the tab start afresh: the catalog window was opened.
void collections_tab_opened(void);

namespace cattab {

// The mod runs a script of someone else's.
bool runs_script(int row);
// "Runs a script: ..." with the mods of rows that do, quietly; nothing when none does. Not our built-in ones.
void scripts(const int *rows, int n);
// The tab was not drawn last frame (another tab or screen was up): reload and put the cursor back.
bool entered(int *last_frame);

}   // namespace cattab
