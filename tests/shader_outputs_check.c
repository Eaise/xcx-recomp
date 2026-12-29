// Read a synthetic shader pair through the same file and digest code as a draw.
#include <stdio.h>
#include "shader_outputs.h"

void rt_mods_shutdown(void) {}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    ShaderOutputs out = {0};
    outputs_open(&out, argv[1]);
    uint8_t key[32] = {0}, *code, *text;
    key[0] = atoi(argv[2]);
    uint64_t a, b;
    if (outputs_read(&out, key, &code, &a, &text, &b)) {
        if (text[b]) return 3;
        printf("%llu %llu %d %s", (unsigned long long)a, (unsigned long long)b, code[0], text);
        free(code);
        free(text);
    } else printf("miss");
    if (out.file) plat_file_close(out.file);
    free(out.entries);
    return 0;
}
