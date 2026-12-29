// Read-only snapshot of translated shader pairs made by tools/pack_shader_cache.py. The index and file
// belong to the process, like the translator identity. Positional reads let preparation and draws share it.
#pragma once
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "sha256.h"

#define SHADER_OUTPUT_FILE "shader-outputs.pack"
#define OUTPUT_LIMIT (16u << 20)

typedef struct {
    uint8_t key[32];
    uint64_t offset;
    uint32_t spv, json;
    uint8_t digest[32];
} ShaderOutput;
_Static_assert(sizeof(ShaderOutput) == 80, "shader output index record");

typedef struct {
    PlatFile *file;
    ShaderOutput *entries;
    uint32_t count;
} ShaderOutputs;

static int output_compare(const void *key, const void *entry) {
    return memcmp(key, ((const ShaderOutput *)entry)->key, 32);
}

// Called once, before any shader lookup. A missing or damaged snapshot leaves the loose cache in use.
static void outputs_open(ShaderOutputs *out, const char *path) {
    PlatFile *f = plat_file_open_shared(path);
    if (!f) return;
    PlatFileId id;
    struct { char magic[8]; uint32_t count, stride; } h;
    ShaderOutput *entries = NULL;
    if (!plat_file_id(f, &id) || plat_file_pread(f, &h, sizeof h, 0) != sizeof h ||
        memcmp(h.magic, "XCXOUT01", 8) || !h.count || h.count > 524288 || h.stride != sizeof *entries) goto bad;
    uint32_t bytes = h.count * sizeof *entries;
    uint64_t next = sizeof h + bytes;
    if (next > id.size || !(entries = malloc(bytes)) || plat_file_pread(f, entries, bytes, sizeof h) != bytes) goto bad;
    for (uint32_t i = 0; i < h.count; i++) {
        const ShaderOutput *e = entries + i;
        if ((i && memcmp(e[-1].key, e->key, 32) >= 0) || e->offset != next || e->spv < 20 || e->spv % 4 ||
            !e->json || e->spv > OUTPUT_LIMIT || e->json > OUTPUT_LIMIT - e->spv) goto bad;
        next += e->spv + e->json;
    }
    if (next != id.size) goto bad;
    *out = (ShaderOutputs){f, entries, h.count};
    return;
bad:
    free(entries);
    plat_file_close(f);
}

static int outputs_read(const ShaderOutputs *out, const uint8_t key[32], uint8_t **spv, uint64_t *spv_size,
                        uint8_t **json, uint64_t *json_size) {
    if (!out->count) return 0;
    const ShaderOutput *e = bsearch(key, out->entries, out->count, sizeof *e, output_compare);
    if (!e) return 0;
    uint32_t bytes = e->spv + e->json;
    uint8_t *pair = malloc(bytes);
    if (!pair) return 0;
    if (plat_file_pread(out->file, pair, bytes, e->offset) != bytes) return free(pair), 0;
    // Cover the key and lengths too. A corrupted index must not substitute another valid program.
    Sha256 hash;
    uint8_t digest[32];
    sha256_init(&hash);
    sha256_update(&hash, e, offsetof(ShaderOutput, digest));
    sha256_update(&hash, pair, bytes);
    sha256_final(&hash, digest);
    if (memcmp(digest, e->digest, sizeof digest)) return free(pair), 0;
    uint8_t *text = malloc(e->json + 1);
    if (!text) return free(pair), 0;
    memcpy(text, pair + e->spv, e->json);
    text[e->json] = 0;
    uint8_t *code = realloc(pair, e->spv);
    *spv = code ? code : pair;
    *spv_size = e->spv;
    *json = text;
    *json_size = e->json;
    return 1;
}
