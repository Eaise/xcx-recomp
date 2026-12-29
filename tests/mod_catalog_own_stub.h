// No mod of these tests has files on a page of its own (runtime/mod_catalog_found.h, mod_files.h, mod_found.h).
#pragma once
extern "C" {
#include "mod_catalog_found.h"
#include "mod_found.h"
const CatOwn *cat_own(int) { return NULL; }
const CatOwn *cat_own_show(int) { return NULL; }
int cat_own_plan(int, CatGetPlan *) { return 0; }
ModFile *cat_own_files(int, const CatGetPlan *) { return NULL; }
void cat_file_why(const ModFileError *, char *out, size_t cap) { if (cap) out[0] = 0; }
static int (*own_install)(ModFile *, int);   // a test may answer it
int mod_files_install(ModFile *f, int n) { return own_install ? own_install(f, n) : 0; }
int mod_files_failed(ModFileError *, char *) { return 0; }
void mod_files_tidy(void) {}
void mod_found_downloads(const char *) {}
}
