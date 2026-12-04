/* The Xbox 360 runs one title at a time: the game is the engine's title,
 * DXEngine.xex, which the launcher hands over to with xsdk_launch -- the
 * launcher's title ends there, and the engine's starts with the launch data:
 * its words, one a line, and --return-to=, the launcher's own title, which
 * the engine starts again as it ends, its end in that start's launch data
 * (the hand-back, app/handoff.h). So a game started here never comes back
 * to this process: dxl_game_start_* returns only when the hand-over failed.
 * The environment's changes go as --env= words, which the engine sets
 * itself (the console has no environment). No other program is run and
 * waited for: an engine's --version is the file its build writes beside its
 * title, and dxl-cli's --probe --ini the console's own probe, which has
 * nothing to crash on (dxl_run_capture_until).
 */
#include "platform/process.h"
#include "platform/gpu_probe.h"
#include "core/paths.h"
#include "core/renderers.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xsdk/xam.h>

/* The words, a path's slashes as the engine's own (it takes either), into
 * the launch data: one a line */
extern char **environ;

/* An --env= word of the launch data. A value of lines cannot be one: the
 * engine takes each line of its launch data for a word (DXEngine's
 * MainGame.cpp, ConsoleArgs). The pad mappings' (SDL_GAMECONTROLLERCONFIG, a
 * line a mapping) go to a file instead, which the engine's SDL reads by its
 * SDL_GAMECONTROLLERCONFIG_FILE, no longer cut at their first line nor past
 * the launch data's 1,020 bytes; any other such value is refused, as a word
 * of lines is (bugs.md LPORT.25). */
/* Why the launch data was not made: too long for a title's, a word or a
 * value of lines, the pad mappings' file not written */
enum { LAUNCH_LONG = -1, LAUNCH_LINES = -2, LAUNCH_PADS = -3 };

static int env_word(const char *e, char *data, size_t size, size_t *used) {
    static const char pads[] = "SDL_GAMECONTROLLERCONFIG=";
    char word[sizeof "SDL_GAMECONTROLLERCONFIG_FILE=" + sizeof DXL_ENGINE_PADS];
    if (strchr(e, '\n')) {
        if (strncmp(e, pads, sizeof pads - 1)) return LAUNCH_LINES;
        char *dir = dxl_path_dirname(DXL_ENGINE_PADS);
        dxl_path_mkdirs(dir);
        free(dir);
        FILE *f = fopen(DXL_ENGINE_PADS, "wb");
        if (!f) return LAUNCH_PADS;
        const char *v = e + sizeof pads - 1;
        size_t len = strlen(v);
        int ok = fwrite(v, 1, len, f) == len;
        if (fclose(f) != 0) ok = 0;
        if (!ok) return LAUNCH_PADS;
        snprintf(word, sizeof word, "SDL_GAMECONTROLLERCONFIG_FILE=%s", DXL_ENGINE_PADS);
        e = word;
    }
    int n = snprintf(data + *used, size - *used, "--env=%s\n", e);
    if (n < 0 || (size_t)n >= size - *used) return -1;
    *used += (size_t)n;
    return 0;
}

static int launch_data(char *const argv[], char *const env[], char *data, size_t size) {
    size_t used = 0;
    /* The engine's switches this title was given (its DXLauncher.args'
     * --env=, src/main.c), as a desktop's child inherits them */
    for (char **e = environ; e && *e; e++) {
        if (strncmp(*e, "DXE_", 4) && strncmp(*e, "DXCAP_", 6)) continue;
        int rc = env_word(*e, data, size, &used);
        if (rc != 0) return rc;
    }
    for (size_t i = 0; env && env[i]; i++) {
        if (!strchr(env[i], '=')) continue;
        int rc = env_word(env[i], data, size, &used);
        if (rc != 0) return rc;
    }
    for (size_t i = 1; argv[i]; i++) {
        if (strchr(argv[i], '\n')) return LAUNCH_LINES;
        int n = snprintf(data + used, size - used, "%s\n", argv[i]);
        if (n < 0 || (size_t)n >= size - used) return -1;
        used += (size_t)n;
    }
    int n = snprintf(data + used, size - used, "--return-to=game:/DXLauncher.xex\n");
    if (n < 0 || (size_t)n >= size - used) return -1;
    return (int)(used + (size_t)n);
}

int dxl_game_start_argv(dxl_game *g, char *const argv[], char *const env[], const char *workdir,
                        const char *log_path, dxl_err *err) {
    (void)workdir;
    (void)log_path;
    memset(g, 0, sizeof *g);
    char data[XSDK_LAUNCH_DATA_MAX_BYTES];
    int size = launch_data(argv, env, data, sizeof data);
    if (size == LAUNCH_LINES) {
        dxl_err_set(err, "a word of the game's holds a line break, which a title's launch data cannot carry");
        return -1;
    }
    if (size == LAUNCH_PADS) {
        dxl_err_set(err, "the pad mappings' file was not written (%s): %s", DXL_ENGINE_PADS, strerror(errno));
        return -1;
    }
    if (size < 0) {
        dxl_err_set(err, "the game's words are more than the %d bytes a title's launch data holds",
                    XSDK_LAUNCH_DATA_MAX_BYTES);
        return -1;
    }
    xsdk_launch(argv[0], data, (size_t)size);
    dxl_err_set(err, "%s did not start: %s", argv[0], strerror(errno));
    return -1;
}

int dxl_game_start_marked(dxl_game *g, char *const argv[], char *const env[], const char *workdir,
                          const char *log_path, dxl_instance *inst, dxl_err *err) {
    (void)inst;
    return dxl_game_start_argv(g, argv, env, workdir, log_path, err);
}

int dxl_game_wait(dxl_game *g, dxl_instance *inst, int ms, char **line) {
    (void)inst;
    (void)ms;
    if (line) *line = NULL;
    g->ended = 1;
    return DXL_GAME_ENDED;
}

void dxl_game_send(dxl_game *g, const char *line) {
    (void)g;
    (void)line;
}

void dxl_game_stop(dxl_game *g) { (void)g; }

void dxl_game_kill(dxl_game *g) { (void)g; }

int dxl_game_clean(const dxl_game *g) { return g->ended && g->status == 0 && !g->signal; }

void dxl_game_close(dxl_game *g) {
    free(g->pending);
    g->pending = NULL;
}

int dxl_run_capture(char *const argv[], int timeout_ms, char *out, size_t size, char *errs, size_t errs_size,
                    int *status, dxl_err *err) {
    return dxl_run_capture_until(argv, timeout_ms, NULL, out, size, errs, errs_size, status, err);
}

/* An engine's --version, which the console cannot ask it: the file its
 * build writes beside its title as it prints it (DXEngine's
 * cmake/xbox360_version.cmake), <title>.version, read in its place */
static int version_file(const char *title, char *out, size_t size, int *status) {
    size_t n = strlen(title);
    if (n < 4 || strcmp(title + n - 4, ".xex") != 0) return -1;
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%.*s.version", (int)(n - 4), title);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t got = size ? fread(out, 1, size - 1, f) : 0;
    fclose(f);
    if (size) out[got] = '\0';
    if (status) *status = 0;
    return 0;
}

/* dxl-cli --probe --ini, which the window and the run ask for the GPU: the
 * console's probe (platform/xbox360/gpu_probe.c), the same facts every
 * time, as that section, in this process. */
static int probe_ini(char *out, size_t size, int *status) {
    dxl_gpu_probe p;
    if (dxl_gpu_probe_run(&p, 0) != 0) return -1;
    char *text = dxl_gpu_probe_to_ini(&p);
    if (!text) return -1;
    if (size) snprintf(out, size, "%s", text);
    free(text);
    if (status) *status = 0;
    return 0;
}

int dxl_run_capture_until(char *const argv[], int timeout_ms, const atomic_int *stop, char *out, size_t size,
                          char *errs, size_t errs_size, int *status, dxl_err *err) {
    (void)timeout_ms;
    (void)stop;
    if (out && size) out[0] = '\0';
    if (errs && errs_size) errs[0] = '\0';
    if (status) *status = -1;
    if (argv[1] && !strcmp(argv[1], "--version") && !argv[2] && version_file(argv[0], out, size, status) == 0)
        return 0;
    if (argv[1] && !strcmp(argv[1], "--probe") && argv[2] && !strcmp(argv[2], "--ini") && !argv[3] &&
        probe_ini(out, size, status) == 0)
        return 0;
    dxl_err_set(err, "%s: the console runs one title at a time, none waited for", argv[0]);
    return -1;
}

size_t dxl_game_handback(char *buf, size_t size) {
    if (!size) return 0;
    size_t n = xsdk_launch_data(buf, size - 1);
    buf[n] = '\0';
    return strncmp(buf, "status ", 7) && !strstr(buf, "\nstatus ") ? 0 : n;
}
