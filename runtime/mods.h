// Native lifecycle only. No guest, renderer or input access.
#pragma once
void rt_mods_start(void);
void rt_mods_shutdown(void);
void rt_mods_look_again(void);   // which mods are on, or whether one can run, changed: the scripts start and stop to match. Any thread.
int rt_mods_in_play(const char *dir);   // whether the mod in this folder can start and stop in play: mod_in_play.h, and no mod that is on needs it
// Author mode (the MOD_AUTHOR_MODE setting, docs/lua-mods.md): before rt_mods_start, a seed other than 0 turns it on.
void rt_mods_author(unsigned seed);
int rt_mods_author_on(void);   // the Lua mods run in author mode (the Mods tab says so)
typedef struct ModAction ModAction;
int rt_mods_ui_submit(const ModAction *action);

struct ModIntent;
int rt_mods_ui_intent(const struct ModIntent *intent);
