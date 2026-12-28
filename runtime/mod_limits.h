// How much of a mod's files is read: one place, so the readers, the notes for authors
// (mod_notes.h) and the rules file (tools/data/mod-check/mod-rules.json) say the same. Only numbers, no other header.
// tests/mod_rules_table_test.py holds them against the rules file and against the readers that keep a number of their own.
#pragma once

// a mod's own files
#define MOD_LIMIT_JSON_BYTES (1024u * 1024u)      // mod.json
#define MOD_LIMIT_SCRIPT_JSON_BYTES 65536u        // mod.json when it names the script (mod_package.c)
#define MOD_LIMIT_INI_BYTES 4096u                 // mod.ini
#define MOD_LIMIT_SCRIPT_BYTES 65536u             // the script (MOD_SOURCE_LIMIT, mod_internal.h)
#define MOD_LIMIT_JSON_LEVELS 32                  // lists and objects in each other under the file's own {}
#define MOD_LIMIT_ID 64                           // bytes of a mod's id or folder name
