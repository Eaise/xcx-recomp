// A mod's box on the field: the shapes the draw of a WebAssembly mod gave (runtime/wasm_mod.h), checked and drawn.
#pragma once
#include <stdint.h>
#include "imgui.h"
#include "../wasm_draw.h"

// A panel, a quad or a bar, checked: v in pixels of 720p from X, Y; u: pixels one is. A text turned about the point it is
// placed by. A mod's page has them too (screen_page.cpp).
void mod_box_shape(ImDrawList *dl, uint32_t what, uint32_t style, const float *v, ImU32 color, ImU32 line, float X, float Y, float u, uint64_t now_ms);
void mod_box_turned(ImDrawList *dl, uint32_t style, float size, float angle, ImU32 color, const char *str, ImVec2 at, ImFont *f);

typedef void (*ModBoxLeftOut)(int mod, const char *why);

// The box with its right end at `right`. left_out is told why a shape, or the whole box, is not drawn; mod: what it and name are given. name: a {name} in a text. u: pixels a 720p pixel is.
void mod_box_draw(ImDrawList *dl, const WasmBox *box, const WasmShape *shapes, int n, float right, float top, float u, ImFont *font,
                  uint64_t now_ms, WasmDrawName name, ModBoxLeftOut left_out, int mod);
