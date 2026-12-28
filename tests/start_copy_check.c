// plat_start_copy on the real platform file (runtime/platform/linux.c or win32.c, built with the rest of the game left
// out): the copy gets every entry of set, replacing one of the same name, loses the names in drop, keeps the rest, and
// this process's own environment stays as it was. The copy is this same program: it writes what it was given to a file.
// With "restart" as a second argument the same through plat_restart, which on Linux runs the program again in this process
// at plat_exit(0): the process id stays, set isn't added, and no descriptor past stderr is left open.
// Built and run by tests/start_copy_test.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform/platform.h"

#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

// the rest of the game's one call into the platform file's exit path
void rt_mods_shutdown(void) {}

static const char *const names[] = {"SC_NEW", "SC_CHANGED", "SC_DROPPED", "SC_KEPT", "SC_KEPT_LONGER", "SC_LAST"};
enum { NAMES = sizeof names / sizeof *names };

static void seen(char *out, size_t cap) {
    size_t n = 0;
    out[0] = 0;
    for (int i = 0; i < NAMES; i++) {
        const char *v = getenv(names[i]);
        n += (size_t)snprintf(out + n, cap - n, "%s=%s\n", names[i], v ? v : "(none)");
    }
}

int main(int argc, char **argv) {
    char text[1024], tmp[1024];
    if (argc != 2 && argc != 3) return 2;
    const int restart = argc == 3;
    seen(text, sizeof text);
    if (!getenv("SC_DROPPED")) {   // the copy
        if (restart) {
            const char *was = getenv("SC_PID");
            size_t n = strlen(text);
            snprintf(text + n, sizeof text - n, "%s process", was && strtoul(was, NULL, 10) == plat_process_id() ? "same" : "new");
#ifndef _WIN32
            if (fcntl(50, F_GETFD) != -1) return 5;   // left open by the first run
#endif
        }
        snprintf(tmp, sizeof tmp, "%s.part", argv[1]);
        FILE *f = fopen(tmp, "wb");
        if (!f) return 3;
        fputs(text, f);
        fclose(f);
        return rename(tmp, argv[1]) ? 4 : 0;
    }
    static const char *const set[] = {"SC_NEW=a b", "SC_CHANGED=after", "SC_LAST=x=y", NULL};
    static const char *const drop[] = {"SC_DROPPED", "SC_KEP", "SC_NOT_THERE", NULL};
    if (restart) {
        char pid[16];
        snprintf(pid, sizeof pid, "%u", plat_process_id());
        plat_setenv("SC_PID", pid);
#ifndef _WIN32
        if (dup2(1, 50) != 50) return 6;
#endif
        if (!plat_restart(set, drop)) return 7;
        plat_exit(0);
    }
    if (!plat_start_copy(set, drop)) {
        printf("FAIL: the copy did not start\n");
        return 1;
    }
    char after[1024];
    seen(after, sizeof after);
    if (strcmp(text, after)) {
        printf("FAIL: this process's own environment changed:\n%s", after);
        return 1;
    }
    printf("started\n");
    return 0;
}
