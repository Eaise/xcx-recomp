// Installs of several mods asked for in one question: what a collection lacks and the library has, and every update there is. Each
// mod is an install of its own in the queue (mod_catalog_queue.h), so one that fails stops none of the others. Menu thread.
#pragma once
#include "mod_catalog_collections.h"
#include "mod_catalog_need.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CAT_MANY_MAX 64    // installs in one question
#define CAT_MANY_COMES 128 // mods they download together

typedef struct {
    int row[CAT_MANY_MAX], n;           // the mods asked for that can be had
    char id[CAT_MANY_MAX][CAT_ID];      // theirs: rows may be built again before the answer
    int comes[CAT_MANY_COMES], comes_n; // rows of all that is downloaded for them, each once
    uint64_t bytes;                     // its size; 0 when one of them isn't known
} CatGetMany;

// What of collection c isn't here or can't go on for lack of something, and the library can help with. Takes it out of plan, which
// cat_collection_plan has just made: what stays in its missing and skipped can't be helped. Turns nothing off, as a collection never
// does: a mod that would is left where it was. plan's missing_why says why for each that is still missing.
void cat_collection_get(const CatCollection *c, CatCollectionPlan *plan, CatGetMany *out);

// 1: the player went back from the very version the update brings. Update all leaves it out; its own Update brings
// it again.
int cat_update_went_back(const CatRow *r);

// Every mod with an update the game can fetch, the mods themselves only: what a new version needs besides, the queue asks about when
// its turn comes (CAT_QUEUE_CHANGED). left (CAT_MODS_MAX): the ones that can't be had now; cat_get_update says why.
void cat_updates_get(CatGetMany *out, int *left, int *left_n);

// Hands them to the queue. collection: they turn on, and what really went on is noted as the collection's
// (cat_collection_notes_add); NULL: updates, each stays on or off as it is. Returns how many the queue took.
int cat_get_many_add(const CatGetMany *m, const CatCollection *collection);

#ifdef __cplusplus
}
#endif
