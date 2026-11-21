/* deusex-launcher: DXLauncher, the desktop's launcher for Deus Ex.
 *
 * One start is app/run.h's; its screens are the launcher's window
 * (screens/window.h), which opens only when one is due (docs/LAUNCHER.md).
 */
#define _GNU_SOURCE
#include "app/run.h"
#include "platform/startup.h"
#include "screens/window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DXL_VERSION
#define DXL_VERSION "unversioned"
#endif

static atomic_int stop;

#ifdef DXL_ARGS_FILE
/* A console's title starts with no command line (port.cmake's
 * DXL_ARGS_FILE: the Xbox 360's): its words, one a line, from that file
 * beside it, as the engine takes its DXEngine.args, a word --env=NAME=VALUE
 * setting that variable; the title's name alone where the file is not
 * there. */
static char **args_file(char *self, int *argc) {
    static char *none[2];
    none[0] = self;
    *argc = 1;
    FILE *f = fopen(DXL_ARGS_FILE, "rb");
    if (!f) return none;
    char **words = calloc(64, sizeof *words);
    char line[1024];
    int n = 0;
    words[n++] = self;
    while (n < 63 && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        /* --env=NAME=VALUE: a variable of the environment the console has
         * none of, as the engine's words set one */
        char *equals = strncmp(line, "--env=", 6) ? NULL : strchr(line + 6, '=');
        if (equals) {
            *equals = '\0';
            setenv(line + 6, equals + 1, 1);
        } else if (line[0]) {
            words[n++] = strdup(line);
        }
    }
    fclose(f);
    words[n] = NULL;
    *argc = n;
    return words;
}
#endif

int main(int argc, char **argv) {
#ifdef DXL_ARGS_FILE
    if (argc <= 1) argv = args_file(argc > 0 ? argv[0] : "DXLauncher", &argc);
#endif
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) {
            printf("deusex-launcher %s\n", DXL_VERSION);
            return 0;
        }
        if (strcmp(argv[i], "--help") == 0) {
            printf("usage: deusex-launcher [--game=<dir>] [--profile=<id>] [--play] [--big-screen] "
                   "[the original's command line...]\n"
                   "       deusex-launcher --install-desktop | --remove-desktop\n"
                   "dxl-cli --help says more: the same start, with no window.\n");
            return 0;
        }
        if (strcmp(argv[i], "--install-desktop") == 0) return dxl_window_desktop_entry(1);
        if (strcmp(argv[i], "--remove-desktop") == 0) return dxl_window_desktop_entry(0);
    }
    dxl_startup(&stop, dxl_window_wake);

    dxl_window *w = dxl_window_new(DXL_VERSION, &stop);
    dxl_run_ui ui;
    dxl_window_ui(w, &ui);
    int rc = dxl_run_main(argc, argv, &ui, &stop);
    dxl_startup_ended();
    dxl_window_free(w);
    return rc;
}
