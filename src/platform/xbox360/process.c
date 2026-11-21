/* The Xbox 360 runs one title at a time: the game is the engine's title,
 * DXEngine.xex, which the launcher hands over to with xsdk_launch -- the
 * launcher's title ends there, and the engine's starts with the launch data:
 * its words, one a line, and --return-to=, the launcher's own title, which
 * the engine starts again as it ends, its end in that start's launch data
 * (the hand-back, app/handoff.h). So a game started here never comes back
 * to this process: dxl_game_start_* returns only when the hand-over failed.
 * The environment's changes go as --env= words, which the engine sets
 * itself (the console has no environment). No other program is run and
 * waited for, so the engine is never asked --version (core/engine_args.h
 * takes its features from the app's file instead), and no browser opens a
 * link.
 */
#include "platform/process.h"
#include "core/paths.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xsdk/xam.h>

/* The words, a path's slashes as the engine's own (it takes either), into
 * the launch data: one a line */
static int launch_data(char *const argv[], char *const env[], char *data, size_t size) {
    size_t used = 0;
    for (size_t i = 0; env && env[i]; i++) {
        if (!strchr(env[i], '=')) continue;
        int n = snprintf(data + used, size - used, "--env=%s\n", env[i]);
        if (n < 0 || (size_t)n >= size - used) return -1;
        used += (size_t)n;
    }
    for (size_t i = 1; argv[i]; i++) {
        if (strchr(argv[i], '\n')) return -1;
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

int dxl_open_url(const char *url) {
    (void)url;
    return -1;
}

int dxl_open_path(const char *path) {
    (void)path;
    return -1;
}

int dxl_run_capture(char *const argv[], int timeout_ms, char *out, size_t size, char *errs, size_t errs_size,
                    int *status, dxl_err *err) {
    return dxl_run_capture_until(argv, timeout_ms, NULL, out, size, errs, errs_size, status, err);
}

int dxl_run_capture_until(char *const argv[], int timeout_ms, const atomic_int *stop, char *out, size_t size,
                          char *errs, size_t errs_size, int *status, dxl_err *err) {
    (void)timeout_ms;
    (void)stop;
    if (out && size) out[0] = '\0';
    if (errs && errs_size) errs[0] = '\0';
    if (status) *status = -1;
    dxl_err_set(err, "%s: the console runs one title at a time, none waited for", argv[0]);
    return -1;
}
