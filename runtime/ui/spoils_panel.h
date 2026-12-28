// The Battle spoils panel (ui/spoils_panel.cpp): what Streamlined took after a fight, low in the middle of the picture.
#pragma once
#include "imgui.h"

// Adds the characters of the game's names that the overlay's main font lacks, merged into it. Call after the atlas's main
// font (latin: its file), last before the atlas is uploaded.
void spoils_panel_font(ImFontAtlas *fa, float px, const void *latin, int latin_size);
// The game's own numerals (ui/game_font.cpp; Roboto's digits when the game file can't be read). ui/menu.cpp owns the font.
void spoils_panel_numerals(ImFont *f);
// Descriptor sets the panel's textures need (its frame's pieces, ui/ui_pieces.h); registers them, so call it before
// ImGui's Vulkan back end is made and add the result to its DescriptorPoolSize.
int spoils_panel_pool_need(void);
bool spoils_panel_font_old(void);             // the game's names need characters the atlas was made without
bool spoils_panel_live(void);                 // a list is up, or about to be
void spoils_panel_draw(int w, int h, bool behind);   // into the picture, w x h; behind the menu while that is open
