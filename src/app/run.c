#define _GNU_SOURCE
#include "app/run.h"
#include "core/argv.h"
#include "core/cmdline.h"
#include "core/dxcontroller.h"
#include "core/engine_args.h"
#include "core/engine_sections.h"
#include "core/engine_settings.h"
#include "core/padmap.h"
#include "core/log.h"
#include "core/servers.h"
#include "core/paths.h"
#include "platform/fs.h"
#include "platform/net.h"
#include "platform/os.h"
#include "platform/process.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __GLIBC__
#include <gnu/libc-version.h>
#endif

#define HANDOFF_TIMEOUT_MS 30000   /* the original's SendMessageTimeout */
#define VERSION_TIMEOUT_MS 5000
#define RESOLVE_TIMEOUT_MS 5000    /* the server browser's lookups' */
/* The engine's own folder, which a run of it without --userdir writes. */
#ifdef _WIN32
#define ENGINE_OWN_DIR "%LOCALAPPDATA%\\DXEngine"
#else
#define ENGINE_OWN_DIR "~/.config/DXEngine"
#endif
#define PACKAGE DXL_GAME_PACKAGE

/* ---- the command line --------------------------------------------- */

static int take(const char *arg, const char *name, const char **value) {
    size_t n = strlen(name);
    if (strncmp(arg, name, n) != 0) return 0;
    if (arg[n] == '=') { *value = arg + n + 1; return 1; }
    return 0;
}

int dxl_run_parse(int argc, char **argv, dxl_run_options *opt, char **words, dxl_err *err) {
    memset(opt, 0, sizeof *opt);
    char **rest = dxl_xmalloc(((size_t)argc + 1) * sizeof *rest);
    int n = 0;
    rest[n++] = argc > 0 ? argv[0] : "deusex-launcher";
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        /* A link's server is the launcher's to join, not a word of the
         * original's. */
        char link[256];
        if (dxl_server_link(a, link, sizeof link)) { opt->join = a; continue; }
        /* What begins as a link and is none is no word of the original's
         * either: its ?INI= and USERINI= would name the inis both programs
         * open and write. */
        if (dxl_server_link_like(a)) { opt->refused = a; continue; }
        if (strncmp(a, "--", 2) != 0) { rest[n++] = argv[i]; continue; }
        if (take(a, "--game", &opt->game) || take(a, "--profile", &opt->profile) || take(a, "--mod", &opt->mod))
            continue;
        if (strcmp(a, "--play") == 0) { opt->play = 1; continue; }
        if (strcmp(a, "--dry-run") == 0) { opt->dry = 1; continue; }
        if (strcmp(a, "--print-command") == 0) { opt->print_command = 1; continue; }
        if (strcmp(a, "--import") == 0) { opt->import_only = 1; continue; }
        dxl_err_set(err, "no option %s", a);
        free(rest);
        return -1;
    }
    rest[n] = NULL;
    *words = dxl_cmdline_join(n, rest);
    free(rest);
    return 0;
}

/* ---- the report of a stop ------------------------------------------ */

static void stop_with(dxl_run *r, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->message, sizeof r->message, fmt, ap);
    va_end(ap);
    dxl_log("%s", r->message);
}

/* What a screen with no window says instead: the last run's end on
 * Recovery, what it wants elsewhere. */
static void say_view(dxl_run *r, dxl_view v) {
    char line[600];
    switch (v) {
    case DXL_VIEW_RECOVERY: {
        /* As the window's Recovery has it: the record where it is the last
         * run's, -safe's words, or none known. */
        int safe = r->decision.screen == DXL_SCREEN_MAIN_SAFE;
        if (dxl_lastrun_shown(&r->last, !safe) && !r->last.clean) {
            dxl_lastrun_describe(&r->last, line, sizeof line);
            fprintf(stderr, "The last run of profile %s did not end cleanly: %s.\n",
                    r->session.profile.id, line);
        } else if (safe) {
            fprintf(stderr, "Safe mode: the Recovery screen is the launcher's window's.\n");
        } else {
            fprintf(stderr, "The last run of profile %s did not end cleanly: how is not known, it left no record.\n",
                    r->session.profile.id);
        }
        char *log = dxl_path_join(r->session.profile.logs_dir, DXL_LASTRUN_LOG);
        char *tail = dxl_lastrun_tail(log, 8);
        if (tail) fprintf(stderr, "The end of its log, %s:\n%s\n", log, tail);
        free(tail);
        free(log);
        fprintf(stderr, "Its Running.ini is %s: remove it to play again without the Recovery screen.\n",
                dxl_sentinel_path(&r->sentinel));
        break;
    }
    case DXL_VIEW_GRAPHICS:
        fprintf(stderr, "-changevideo: the Graphics screen is the launcher's window's.\n");
        break;
    case DXL_VIEW_FIRST_RUN:
        fprintf(stderr, "No profile yet: give the game's folder, --game=<dir>.\n");
        break;
    default:
        break;
    }
}

/* ---- the engine ------------------------------------------------------ */

/* The version a loader's error says the program needs of a library
 * ("version `GLIBC_2.44' not found"): its name and number into what. */
static int needs_version(const char *errs, char *what, size_t size) {
    const char *v = strstr(errs, "version `");
    if (!v) return 0;
    v += 9;
    size_t n = strcspn(v, "'\n");
    if (!n || v[n] != '\'') return 0;
    snprintf(what, size, "%.*s", (int)n, v);
    return 1;
}

/* The library a loader's error says the program cannot find. */
static int needs_library(const char *errs, char *what, size_t size) {
    const char *l = strstr(errs, "error while loading shared libraries: ");
    if (!l) return 0;
    l += strlen("error while loading shared libraries: ");
    size_t n = strcspn(l, ":\n");
    if (!n) return 0;
    snprintf(what, size, "%.*s", (int)n, l);
    return 1;
}

/* The loader's first line that is its fault's: not a notice that a preload
 * was ignored ("ERROR: ld.so: object '...' from LD_PRELOAD cannot be
 * preloaded (...): ignored."), which under Steam, whose LD_PRELOAD names
 * its 32-bit overlay too, every 64-bit program prints first, whatever else
 * it says (bugs.md LAPP.24). */
static void first_fault(const char *errs, char *line, size_t size) {
    static const char notice[] = "ERROR: ld.so: object ", ignored[] = ": ignored.";
    line[0] = '\0';
    for (const char *at = errs; *at;) {
        size_t n = strcspn(at, "\n");
        int skip = n >= sizeof notice - 1 + sizeof ignored - 1 && !strncmp(at, notice, sizeof notice - 1) &&
                   !strncmp(at + n - (sizeof ignored - 1), ignored, sizeof ignored - 1);
        if (!skip) {
            snprintf(line, size, "%.*s", (int)n, at);
            return;
        }
        at += n;
        if (*at) at++;
    }
}

int dxl_engine_check(const char *engine, dxl_engine_version *v, char *brief, size_t brief_size, char *why,
                     size_t size) {
    memset(v, 0, sizeof *v);
    if (!engine || !dxl_path_exists(engine)) {
        snprintf(brief, brief_size, "not there");
        snprintf(why, size, "There is no engine at %s.", engine ? engine : "(none)");
        return -1;
    }
    char *argv[] = { (char *)engine, "--version", NULL };
    char out[1024], errs[1024];
    int status = 0;
    dxl_err e = { "" };
    int rc = dxl_run_capture(argv, VERSION_TIMEOUT_MS, out, sizeof out, errs, sizeof errs, &status, &e);
#ifdef DXL_HANDBACK
    /* A console's engine is asked nothing: its version is the file its build
     * writes beside its title (platform/xbox360/process.c), and one without
     * it says so, not "signal -1" */
    if (rc != 0 && rc != DXL_RUN_TIMED_OUT) {
        snprintf(brief, brief_size, "no version file");
        snprintf(why, size, "%s has no DXEngine.version beside it, which says what it can do: the engine's files go "
                 "together (%s).", engine, dxl_err_msg(&e));
        return -1;
    }
#endif
    if (rc == DXL_RUN_TIMED_OUT) {
        snprintf(brief, brief_size, "gives no answer");
        snprintf(why, size, "%s gave no answer to --version in %d seconds: refusing it.", engine,
                 VERSION_TIMEOUT_MS / 1000);
        return -1;
    }
    if (dxl_engine_version_parse(out, v) != 0) {
        char need[96], line[300];
        first_fault(errs, line, sizeof line);
        if (needs_version(errs, need, sizeof need) && !strncmp(need, "GLIBC_", 6)) {
#ifdef __GLIBC__
            const char *here = gnu_get_libc_version();
#else
            const char *here = "an older one";
#endif
            snprintf(brief, brief_size, "needs glibc %s, this system has %s", need + 6, here);
            snprintf(why, size, "%s does not start here: it needs glibc %s, and this system has %s. It was built on "
                     "a newer system than this one: choose an engine built for this one, or build it here.",
                     engine, need + 6, here);
        } else if (needs_version(errs, need, sizeof need)) {
            snprintf(brief, brief_size, "needs %s", need);
            snprintf(why, size, "%s does not start here: it needs %s of a library, which this system lacks (%s).",
                     engine, need, line);
        } else if (needs_library(errs, need, sizeof need)) {
            snprintf(brief, brief_size, "needs %s", need);
            snprintf(why, size, "%s does not start here: it needs %s, which this system lacks.", engine, need);
        } else if (status != 0 || line[0]) {
            snprintf(brief, brief_size, "does not start");
            if (status < 0 || status > 255) {
                /* No exit's code: what ended it, by the platform's name for
                 * it -- Windows' loader so ends a program it cannot start,
                 * saying nothing. */
                char end[96];
                snprintf(why, size, "%s does not start here: %s%s%s", engine, dxl_end_name(status, end, sizeof end),
                         line[0] ? ": " : ".", line);
            } else {
                snprintf(why, size, "%s does not start here (its exit %d)%s%s", engine, status, line[0] ? ": " : ".",
                         line);
            }
        } else {
            snprintf(brief, brief_size, "not DXEngine");
            snprintf(why, size, "%s does not answer --version as DXEngine does: refusing it.", engine);
        }
        return -1;
    }
    if (!dxl_engine_has(v, DXL_ENGINE_NEEDS)) {
        snprintf(brief, brief_size, "%s, without --%s", v->version, DXL_ENGINE_NEEDS);
        snprintf(why, size, "%s (%s) lacks --%s: refusing it, so that nothing writes %s.", engine, v->version,
                 DXL_ENGINE_NEEDS, ENGINE_OWN_DIR);
        return -1;
    }
    return 0;
}

int dxl_run_engine_check(const dxl_session *s, dxl_engine_version *v, char *brief, size_t brief_size, char *why,
                         size_t size) {
    if (dxl_engine_check(s->engine, v, brief, brief_size, why, size) != 0) return -1;
    /* A game known by its packages, its exe not a stock one: only to an
     * engine that takes such a folder, which an older one refuses (bugs.md
     * D.89). */
    if (s->install.by_packages && !dxl_engine_has(v, DXL_ENGINE_BY_PACKAGES)) {
        snprintf(brief, brief_size, "%.120s, without %s", v->version, DXL_ENGINE_BY_PACKAGES);
        snprintf(why, size, "%s (%s) plays no game whose System/DeusEx.exe is not a stock one, as this one's is: "
                 "choose a DXEngine with the %s feature, or put the stock DeusEx.exe back (Steam's Verify, "
                 "GOG's repair).", s->engine, v->version, DXL_ENGINE_BY_PACKAGES);
        return -1;
    }
    return 0;
}

char *dxl_engine_in(const char *dir) {
    static const char *const names[] = { "DXEngine" DXL_EXE_SUFFIX };
    for (size_t i = 0; dir && i < sizeof names / sizeof *names; i++) {
        char *p = dxl_path_join(dir, names[i]);
        if (dxl_path_exists(p) && !dxl_path_is_dir(p) && dxl_fs_is_program(p)) return p;
        free(p);
    }
    return NULL;
}

int dxl_engine_pk3_found(const char *path) {
    char *dir = dxl_path_dirname(path);
    char *beside = dxl_path_join(dir, "DXEngine.pk3");
    int found = dxl_path_exists(beside);
    free(beside);
    free(dir);
#ifdef _WIN32
    /* The Windows engine looks beside its exe alone (WidgetResourceData's
     * other places are Linux's). */
    return found;
#else
    if (found || dxl_path_exists("/usr/share/dxengine/DXEngine.pk3")) return 1;
    const char *home = getenv("HOME"), *data = getenv("XDG_DATA_HOME");
    char p[2048];
    if (data && *data) snprintf(p, sizeof p, "%s/dxengine/DXEngine.pk3", data);
    else snprintf(p, sizeof p, "%s/.local/share/dxengine/DXEngine.pk3", home ? home : "");
    if (dxl_path_exists(p)) return 1;
    snprintf(p, sizeof p, "%s/.dxengine/DXEngine.pk3", home ? home : "");
    return dxl_path_exists(p);
#endif
}

/* The engine's --version, before the game: refused without the userdir
 * feature. */
static int check_engine(dxl_run *r, dxl_engine_version *v) {
    char why[700], brief[160];
    if (dxl_run_engine_check(&r->session, v, brief, sizeof brief, why, sizeof why) != 0) {
        stop_with(r, "%s", why);
        return -1;
    }
    dxl_log("engine: %s, %s; features: %s", r->session.engine, v->version, v->features);
    if (r->session.install.by_packages) dxl_log("warning: %s", r->session.install.problem);
    return 0;
}

/* The words and the environment the engine is started with: the
 * profile's extra words (profile.ini's EngineArgs), then
 * DXL_ENGINE_ARGS's. */
static char **engine_argv(const dxl_run *r) {
    const dxl_profile *p = &r->session.profile;
    const char *mine = dxl_profile_get(p, "EngineArgs"), *env = getenv("DXL_ENGINE_ARGS");
    dxl_buf extra;
    dxl_buf_init(&extra);
    if (mine && *mine) dxl_buf_puts(&extra, mine);
    if (env && *env) dxl_buf_word(&extra, env);
    /* A mod that runs from its own System: the engine takes its paths, its
     * config files and its text from there (DXEngine's --system); an
     * engine without the option passes over the word. */
    const char *mod = dxl_profile_get(p, "Mod");
    char *system = mod && *mod ? dxl_mod_own_system(mod) : NULL;
    dxl_engine_command c = {
        .engine = r->session.engine,
        .game = r->session.install.root,
        .ini = p->system_ini,
        .user_ini = p->user_ini,
        .user_dir = p->engine_dir,
        .system_dir = system,
        .url = r->url[0] ? r->url : NULL,
        .extra = extra.data,
        .cmdline = r->words,
    };
    char **argv = dxl_engine_argv(&c);
    dxl_buf_free(&extra);
    free(system);
    return argv;
}

/* The launcher's pad mappings (core/padmap.h): the controllers the mapping
 * wizard made known, the engine's too. */
char *dxl_run_pad_db(const dxl_run *r) { return dxl_path_join(r->session.xdg.data, "gamecontrollerdb.txt"); }

/* SDL3 for the engine's window, its build's SDL backend, the one with the
 * pad, unless the player named one (DXEngine's ENGINE.md, settings and
 * environment); and the pad mappings, Steam's and the launcher's, when the
 * launcher keeps any. */
static char **engine_env(const dxl_run *r) {
    static char *env[3], *pads;
    int n = 0;
    if (!getenv("DXE_DISPLAY_BACKEND")) env[n++] = "DXE_DISPLAY_BACKEND=SDL3";
    char *db = dxl_run_pad_db(r);
    char *config = dxl_padmap_engine_config(getenv("SDL_GAMECONTROLLERCONFIG"), db);
    free(db);
    free(pads);
    pads = NULL;
    if (config) {
        size_t len = strlen(config) + sizeof "SDL_GAMECONTROLLERCONFIG=";
        pads = dxl_xmalloc(len);
        snprintf(pads, len, "SDL_GAMECONTROLLERCONFIG=%s", config);
        free(config);
        env[n++] = pads;
    }
    env[n] = NULL;
    return env;
}

#ifdef _WIN32
/* A word onto a line as CommandLineToArgvW, the engine's, splits it back:
 * quoted when it is empty or has a space, a tab or a quote; a quote escaped
 * by a backslash, the backslashes before one doubled. */
static void win_word(dxl_buf *b, const char *s) {
    if (*s && !strpbrk(s, " \t\"")) {
        dxl_buf_puts(b, s);
        return;
    }
    dxl_buf_puts(b, "\"");
    size_t bs = 0;
    for (; *s; s++) {
        if (*s == '\\') {
            bs++;
            continue;
        }
        size_t n = *s == '"' ? 2 * bs + 1 : bs;
        for (size_t i = 0; i < n; i++) dxl_buf_add(b, "\\", 1);
        bs = 0;
        dxl_buf_add(b, s, 1);
    }
    for (size_t i = 0; i < 2 * bs; i++) dxl_buf_add(b, "\\", 1);
    dxl_buf_puts(b, "\"");
}
#endif

static void print_command(const dxl_run *r) {
    char **argv = engine_argv(r);
    char **env = engine_env(r);
#ifdef _WIN32
    /* cmd.exe's: the folder, each variable set, the line as CreateProcessW
     * is given it. A POSIX shell's line runs in neither cmd nor PowerShell. */
    dxl_buf line;
    dxl_buf_init(&line);
    dxl_buf_puts(&line, "cd /d ");
    win_word(&line, r->session.install.system_dir);
    for (int i = 0; env[i]; i++) dxl_buf_printf(&line, "\nset \"%s\"", env[i]);
    dxl_buf_puts(&line, "\n");
    for (int i = 0; argv[i]; i++) {
        if (i) dxl_buf_puts(&line, " ");
        win_word(&line, argv[i]);
    }
    printf("%s\n", line.data ? line.data : "");
    dxl_buf_free(&line);
    printf("rem and DXL_LAUNCHER_FD, the launcher's line; output into %s/%s\n",
           r->session.profile.logs_dir, DXL_LASTRUN_LOG);
#else
    char *line = dxl_argv_quoted(argv);
    char *cwd[] = { r->session.install.system_dir, NULL };
    char *dir = dxl_argv_quoted(cwd);
    /* Each variable NAME=value, its value quoted: a quoted name is no
     * assignment to a shell. */
    dxl_buf vars;
    dxl_buf_init(&vars);
    for (int i = 0; env[i]; i++) {
        const char *eq = strchr(env[i], '=');
        char *value[] = { (char *)(eq ? eq + 1 : ""), NULL };
        char *quoted = dxl_argv_quoted(value);
        dxl_buf_printf(&vars, "%.*s=%s ", (int)(eq ? eq - env[i] : 0), env[i], quoted);
        free(quoted);
    }
    printf("cd %s && %s%s\n", dir, vars.data ? vars.data : "", line);
    dxl_buf_free(&vars);
    printf("# and DXL_LAUNCHER_FD, the launcher's line; output into %s/%s\n",
           r->session.profile.logs_dir, DXL_LASTRUN_LOG);
    free(dir);
    free(line);
#endif
    dxl_argv_free(argv);
}

/* ---- the dry run ------------------------------------------------------ */

static const char *view_name(dxl_view v) {
    switch (v) {
    case DXL_VIEW_NONE: return "none: play";
    case DXL_VIEW_HOME: return "Home";
    case DXL_VIEW_FIRST_RUN: return "First run";
    case DXL_VIEW_INSTALL: return "the profile's install";
    case DXL_VIEW_RECOVERY: return "Recovery";
    case DXL_VIEW_GRAPHICS: return "Graphics";
    }
    return "?";
}

/* A screen no one answered (DXL_VIEW_UNANSWERED): 1 for a signal's stop,
 * as a game the launcher stopped ends; DXL_RUN_EXIT_SCREEN for a screen due
 * with no window. */
static int unanswered(dxl_run *r, atomic_int *stop, dxl_view v) {
    if (stop && *stop) {
        dxl_log("%s: stopped before it was answered", view_name(v));
        return 1;
    }
    stop_with(r, "%s is due and there is no window for it", view_name(v));
    return DXL_RUN_EXIT_SCREEN;
}

static void dry_run(dxl_run *r) {
    dxl_session *s = &r->session;
    dxl_profile *p = &s->profile;
    printf("launcher\n");
    printf("  app folder     %s\n", s->app_dir);
    printf("  engine         %s\n", s->engine);
    printf("  command line   \"%s\"\n", r->words);
    printf("  launcher.ini   %s%s\n", s->ini_path, dxl_path_exists(s->ini_path) ? "" : " (not yet written)");
    printf("\nprofile %s (%s)\n", p->id, dxl_profile_exists(p) ? "made" : "not made yet");
    printf("  inis           %s, %s\n", p->system_ini, p->user_ini);
    const char *mod = dxl_profile_get(p, "Mod");
    if (mod && *mod) printf("  mod            %s\n", mod);
    printf("  engine folder  %s\n", p->engine_dir);
    printf("  saves, shots   %s, %s\n", p->save_dir, p->shots_dir);
    printf("  runs           %s\n", p->state_dir);
    printf("\ninstall\n");
    if (s->install.root) {
        printf("  folder         %s\n", s->install.root);
        printf("  build          %s%s\n", s->install.build ? s->install.build->version : "unknown",
               s->install.build ? "" : " (the engine does not play it)");
        if (s->install.problem[0]) printf("  problem        %s\n", s->install.problem);
    } else {
        printf("  none yet%s\n", r->opt.game ? "" : ": --game=<dir> names one");
    }
    if (!dxl_profile_exists(p) && s->install.root) {
        dxl_import im;
        dxl_err e;
        if (dxl_profile_import(p, s->install.system_dir, 1, &im, &e) == 0) {
            printf("\nthe first run would make the profile from\n");
            printf("  DeusEx.ini     %s\n", im.system_from);
            printf("  User.ini       %s\n", im.user_from);
            if (im.engine_from[0]) printf("  engine's own   %s\n", im.engine_from);
            printf("  saves          %d from %s (never Current)\n", im.saves, im.saves_from);
            printf("  shots          %d\n", im.shots);
            if (im.master_replaced) printf("  master server  GameSpy's, closed: 333networks' in its place\n");
        }
    }
    printf("\ndecision\n");
    printf("  action         %s, %s\n", dxl_action_name(r->decision.action), dxl_screen_name(r->decision.screen));
    printf("  screen         %s\n", view_name(r->view));
    printf("  first run      %d (effective)\n", r->decision.effective_first_run);
    printf("  Running.ini    %s\n", dxl_sentinel_exists(&r->sentinel) ? "present: the last run did not end cleanly" : "absent");
    if (r->last.known) {
        char line[600];
        dxl_lastrun_describe(&r->last, line, sizeof line);
        printf("  last run       %s\n", line);
    }
    if (s->install.root && s->install.ok) {
        printf("\nthe engine's command\n  ");
        fflush(stdout);
        print_command(r);
    }
    printf("\nnothing was written.\n");
}

/* ---- the profile ---------------------------------------------------- */

/* The profile's DeusEx.ini and User.ini, the engine's --ini and --userini;
 * but a line's INI= or USERINI=, the original's words, names an ini in the
 * game's System folder, which the engine reads and writes back over those:
 * that one is the launcher's too, seeded and read as the profile's would
 * be. */
static dxl_config *open_config(dxl_run *r) {
    /* Each cut as the engine cuts it (DXL_PARSE_INI): room for its 255
     * characters at UTF-8's three bytes each. */
    char ini_word[3 * DXL_PARSE_INI], user_word[3 * DXL_PARSE_INI];
    const char *ini = dxl_cmd_value(r->words, "INI", DXL_PARSE_INI, ini_word, sizeof ini_word) && ini_word[0]
                          ? ini_word : r->session.profile.system_ini;
    const char *user_ini = dxl_cmd_value(r->words, "USERINI", DXL_PARSE_INI, user_word, sizeof user_word) && user_word[0]
                               ? user_word : r->session.profile.user_ini;
    return dxl_config_open_files(r->session.install.system_dir ? r->session.install.system_dir : ".", PACKAGE, ini,
                                 user_ini);
}

int dxl_run_use_profile(dxl_run *r, const char *id, dxl_err *err) {
    if (dxl_session_use_profile(&r->session, id, err) != 0) return -1;
    dxl_config_free(r->config);
    r->config = NULL;
    if (r->sentinel.path) dxl_sentinel_free(&r->sentinel);
    dxl_sentinel_init(&r->sentinel, r->session.profile.state_dir);
    memset(&r->last, 0, sizeof r->last);
    dxl_lastrun_load(&r->last, r->session.profile.state_dir);
    if (dxl_profile_exists(&r->session.profile)) r->config = open_config(r);
    return 0;
}

/* The profile's mod the one at m, its paths under from given to (core/mods.h,
 * dxl_mod_move_paths), its saves and settings left as they are: DeusEx.ini
 * first -- the run's open copy of it, so that no later save of it writes the
 * old paths back --, then profile.ini's Mod. A retry after a failure
 * half-way finds the paths moved already and leaves them. */
static int move_mod(dxl_run *r, const char *game_system_dir, const char *from, const char *to, const dxl_mod *m,
                    dxl_err *err) {
    dxl_profile *p = &r->session.profile;
    dxl_config *c = r->config && !strcmp(dxl_config_path(r->config), p->system_ini) ? r->config : NULL;
    dxl_ini *own = NULL, *sys = c ? dxl_config_ini(c) : (own = dxl_ini_load(p->system_ini, err));
    if (!sys) return -1;
    /* The paths as they were, for the open copy where nothing is kept. */
    size_t n = dxl_ini_get_all(sys, "Core.System", "Paths", NULL, 0);
    const char **values = dxl_xmalloc((n + 1) * sizeof *values);
    dxl_ini_get_all(sys, "Core.System", "Paths", values, n);
    char **was = dxl_xmalloc((n + 1) * sizeof *was);
    for (size_t i = 0; i < n; i++) was[i] = dxl_xstrdup(values[i]);
    free(values);
    dxl_mod_move_paths(sys, from, to, game_system_dir, m);
    int rc = c ? dxl_config_save(c, err) : dxl_ini_save(own, p->system_ini, err);
    if (rc == 0) {
        const char *had = dxl_profile_get(p, "Mod");
        char *keep = had ? dxl_xstrdup(had) : NULL;
        dxl_profile_set(p, "Mod", m->dir);
        if (dxl_profile_save(p, err) != 0) {
            if (keep) dxl_profile_set(p, "Mod", keep);
            rc = -1;
        }
        free(keep);
    }
    if (rc != 0 && c) {
        dxl_ini_remove(sys, "Core.System", "Paths");
        for (size_t i = 0; i < n; i++) dxl_ini_append(sys, "Core.System", "Paths", was[i]);
    }
    for (size_t i = 0; i < n; i++) free(was[i]);
    free(was);
    dxl_ini_free(own);
    if (rc == 0) dxl_log("profile %s: its mod %s", p->id, m->dir);
    return rc;
}

int dxl_run_set_mod(dxl_run *r, const dxl_mod *m, dxl_err *err) {
    const dxl_install *in = &r->session.install;
    const char *had = dxl_profile_get(&r->session.profile, "Mod");
    if (!had || !*had) {
        dxl_err_set(err, "profile %s is no mod's", r->session.profile.id);
        return -1;
    }
    if (!in->ok) {
        dxl_err_set(err, "profile %s has no game to play the mod on", r->session.profile.id);
        return -1;
    }
    char *from = dxl_xstrdup(had);
    int rc = move_mod(r, in->system_dir, from, m->dir, m, err);
    free(from);
    return rc;
}

int dxl_run_mod_follows(dxl_run *r, const char *game_system_dir, const char *old_root, const char *new_root,
                        dxl_err *err) {
    const char *dir = dxl_profile_get(&r->session.profile, "Mod");
    char *at = dir && *dir && old_root && new_root ? dxl_mod_rebased(dir, old_root, new_root) : NULL;
    dxl_mod m;
    int rc = 0;
    if (!at && dir && *dir && old_root && new_root && strcmp(old_root, new_root) != 0) {
        /* Elsewhere: one that runs from its own System names the game's
         * folders by their absolute paths (dxl_mod_set_paths), given the
         * new folder's; another's are the game's System's, as they are. */
        if (dxl_mod_check(dir, &m, NULL) == 0) {
            if (m.own_system) rc = move_mod(r, game_system_dir, old_root, new_root, &m, err) == 0 ? 1 : -1;
            dxl_mod_free(&m);
        }
    } else if (!at || !strcmp(at, dir)) {
        /* No mod, or that folder again. */
    } else if (dxl_mod_check(dir, &m, NULL) == 0) {
        /* Still where it was: played there, against the game now. */
        dxl_mod_free(&m);
    } else if (dxl_mod_check(at, &m, NULL) == 0) {
        rc = move_mod(r, game_system_dir, old_root, new_root, &m, err) == 0 ? 1 : -1;
        dxl_mod_free(&m);
    }
    free(at);
    return rc;
}

/* ---- the run ---------------------------------------------------------- */

/* Each start's log, emptied first; a start beside a launcher that runs (a
 * bypass word's, an import's, a failed hand-over's) appends to its log,
 * which that launcher is still writing. */
static void open_log(dxl_run *r, int beside) {
    if (r->opt.dry || r->opt.print_command) {
        dxl_log_set_to_file(0);
        dxl_log_set_echo(0);
        return;
    }
    dxl_path_mkdirs(r->session.xdg.state);
    char *path = dxl_path_join(r->session.xdg.state, "launcher.log");
    if (beside) dxl_log_open(path);
    else dxl_log_open_new(path);
    free(path);
}

/* The first run: a profile made by the first run's screens, where --game's
 * install is the first one offered; with no window, from --game's install.
 * 0 to go on; -1 when the player quit there; else the exit code to stop
 * with. */
static int first_run(dxl_run *r, const dxl_run_ui *ui, atomic_int *stop) {
    int screens = ui && ui->view && !r->opt.import_only;
#ifdef DXL_GAME_FOLDER
    /* The console's game is where its deploy puts it: the profile made from
     * there at once, as --game's below, with no first run's screens; with no
     * game there, the first run's one page says where it goes. */
    if (!r->opt.game) {
        /* Its two folders made, an app unpacked from a release having
         * neither: the player's to fill, the page naming the one */
        dxl_fs_mkdir(DXL_GAME_FOLDER);
#ifdef DXL_MODS_FOLDER
        dxl_fs_mkdir(DXL_MODS_FOLDER);
#endif
        dxl_install in;
        if (dxl_install_check(DXL_GAME_FOLDER, &in) == 0) r->opt.game = DXL_GAME_FOLDER;
        else dxl_log("no game in %s (%s): the first run's page says where it goes", DXL_GAME_FOLDER, in.problem);
        dxl_install_free(&in);
    }
    if (r->opt.game) screens = 0;
#endif
    if (screens) {
        int v = ui->view(ui->ctx, r, DXL_VIEW_FIRST_RUN);
        if (v == DXL_VIEW_UNANSWERED) return unanswered(r, stop, DXL_VIEW_FIRST_RUN);
        if (!v) return -1;
        if (dxl_profile_exists(&r->session.profile)) return 0;
        stop_with(r, "the first run made no profile");
        return DXL_RUN_EXIT_NOGAME;
    }
    if (!r->opt.game) {
        say_view(r, DXL_VIEW_FIRST_RUN);
        dxl_log("no profile yet and no --game");
        return DXL_RUN_EXIT_SCREEN;
    }
    dxl_install in;
    if (dxl_install_check(r->opt.game, &in) != 0) {
        stop_with(r, "cannot make a profile from %s: %s", in.root, in.problem);
        dxl_install_free(&in);
        return DXL_RUN_EXIT_NOGAME;
    }
    if (in.problem[0]) dxl_log("warning: %s", in.problem);
    dxl_import report;
    dxl_err e;
    dxl_mod mod;
    if (r->opt.mod && dxl_mod_check(r->opt.mod, &mod, &e) != 0) {
        stop_with(r, "cannot make a mod's profile: %s", dxl_err_msg(&e));
        dxl_install_free(&in);
        return DXL_RUN_EXIT_NOGAME;
    }
    int rc = dxl_session_make_profile(&r->session, &in, r->opt.mod ? &mod : NULL, NULL, &report, &e);
    if (r->opt.mod) dxl_mod_free(&mod);
    dxl_install_free(&in);
    if (rc != 0) {
        stop_with(r, "cannot make the profile: %s", dxl_err_msg(&e));
        return DXL_RUN_EXIT_NOGAME;
    }
    return 0;
}

/* --game on a profile that has one: the profile's install is that one now
 * (the game moved, or another copy of it), kept at once, whatever stops
 * the run after. */
static int repoint(dxl_run *r) {
    dxl_install in;
    if (dxl_install_check(r->opt.game, &in) != 0) {
        stop_with(r, "%s is not an install to play: %s", in.root, in.problem);
        dxl_install_free(&in);
        return DXL_RUN_EXIT_NOGAME;
    }
    char id[96];
    const char *had = dxl_session_install_path(&r->session, dxl_profile_get(&r->session.profile, "Install"));
    char *old_root = had ? dxl_xstrdup(had) : NULL;
    dxl_session_remember_install(&r->session, &in, id, sizeof id);
    const char *was = dxl_profile_get(&r->session.profile, "Install");
    if (!was || strcmp(was, id) != 0) {
        dxl_profile_set(&r->session.profile, "Install", id);
        dxl_log("profile %s: install %s (%s)", r->session.profile.id, id, in.root);
    }
    dxl_err e;
    if (dxl_session_save(&r->session, &e) != 0) dxl_log("warning: %s", dxl_err_msg(&e));
    /* A mod that was in the game's folder, found at its place in this one. */
    else if (dxl_run_mod_follows(r, in.system_dir, old_root, in.root, &e) < 0) dxl_log("warning: %s", dxl_err_msg(&e));
    free(old_root);
    dxl_install_free(&in);
    return 0;
}

/* Home, unless --play or DXL_NO_HOME=1 asked for none. */
static int home_wanted(const dxl_run *r) {
    const char *no_home = getenv("DXL_NO_HOME");
    return !r->opt.play && !(no_home && strcmp(no_home, "1") == 0);
}

static dxl_view view_of(const dxl_run *r) {
    switch (r->decision.screen) {
    case DXL_SCREEN_MAIN_SAFE:
    case DXL_SCREEN_MAIN_RECOVERY:  return DXL_VIEW_RECOVERY;
    case DXL_SCREEN_RENDERER_VIDEO: return DXL_VIEW_GRAPHICS;
    /* The original's first-time renderer page: the first run here is the
     * launcher's own, done by now. */
    case DXL_SCREEN_RENDERER_FIRST:
    case DXL_SCREEN_NONE:           break;
    }
    if (r->decision.action != DXL_ACTION_LAUNCH && r->decision.action != DXL_ACTION_SCREEN)
        return DXL_VIEW_NONE;
    /* The game's RELAUNCH line starts the game again at once, as the
     * original's relaunched DeusEx.exe does (-server a dedicated server). */
    return home_wanted(r) && !r->relaunched ? DXL_VIEW_HOME : DXL_VIEW_NONE;
}

/* Whether another launcher is live now: one other than this run's, each
 * marked running for its whole run, the first or one started beside it
 * (platform/instance.h). A dry run or a printed command, which marks
 * nothing, asks of any. */
static int other_instance(dxl_run *r) {
    char *id = dxl_session_instance_id(&r->session);
    int other = dxl_instance_other_running(r->instance, id);
    free(id);
    return other;
}

static void decide(dxl_run *r) {
    dxl_policy_input in = {
        .cmdline = r->words,
        .first_run = dxl_config_first_run(r->config),
        .other_instance = other_instance(r),
        .running_ini_exists = dxl_sentinel_exists(&r->sentinel),
        .is_client = !dxl_cmd_param(r->words, "server"),
    };
    dxl_policy_decide(&in, &r->decision);
    r->view = view_of(r);
    dxl_log("decision: %s, %s; FirstRun %d; Running.ini %d; screen %s",
            dxl_action_name(r->decision.action), dxl_screen_name(r->decision.screen),
            r->decision.effective_first_run, in.running_ini_exists, view_name(r->view));
}

/* Anti-aliasing off where the GPU multisamples badly (dxl_gpu_msaa_broken,
 * the PowerVR's speckle): whatever the profile's Settings.json asks, or the
 * engine's own 4x where it has none -- a first run's "the engine's
 * defaults". The GPU is asked through dxl-cli --probe, in a process of its
 * own, once a run, and only for a game that would multisample; given up at
 * once at a stop, which then starts no game (play). */
static void antialias_check(dxl_run *r, atomic_int *stop) {
    char *json = dxl_path_join(r->session.profile.engine_dir, "Settings.json");
    char taken[16];
    dxl_es_antialias_taken(json, taken, sizeof taken);
    if (!strcmp(taken, "Off")) {
        free(json);
        return;
    }
    if (!r->gpu_asked) {
        char *cli = dxl_path_join(r->session.app_dir, "dxl-cli" DXL_EXE_SUFFIX);
        char *argv[] = { cli, "--probe", "--ini", NULL };
        char out[4096];
        int status = 0;
        dxl_err e;
        if (dxl_run_capture_until(argv, 10000, stop, out, sizeof out, NULL, 0, &status, &e) != 0 ||
            dxl_gpu_probe_from_ini(out, &r->gpu) != 0) {
            memset(&r->gpu, 0, sizeof r->gpu);
            dxl_log("anti-aliasing: %s --probe gave no answer; %s as it is", cli, taken);
        }
        r->gpu_asked = 1;
        free(cli);
    }
    if (dxl_gpu_msaa_broken(&r->gpu)) {
        char *def = dxl_path_join(r->session.data_dir, "engine-settings.json.default");
        dxl_err e;
        int done = dxl_es_antialias_off(json, def, &e);
        if (done < 0) dxl_log("warning: %s", dxl_err_msg(&e));
        else dxl_log("anti-aliasing: Off, not %s: %s multisamples badly", taken, r->gpu.vulkan_device);
        if (done == 2) dxl_log("%s could not be read: kept as %s" DXL_ES_KEPT ", and written anew", json, json);
        free(def);
    }
    free(json);
}

/* A GPU named for the Vulkan device (Settings.json's RenderDevice.Device)
 * that the engine does not read, which takes its own choice: said, not
 * passed over in silence (bugs.md REN.79). */
static void device_check(const dxl_run *r, const dxl_engine_version *v) {
    if (dxl_engine_has(v, DXL_ENGINE_DEVICE)) return;
    char *json = dxl_path_join(r->session.profile.engine_dir, "Settings.json");
    dxl_engine_settings *es = dxl_es_open(json, NULL);
    const char *gpu = dxl_es_text(es, DXL_ES_DEVICE);
    if (*gpu) dxl_log("engine: no %s feature: its own GPU, not %s", DXL_ENGINE_DEVICE, gpu);
    dxl_es_free(es);
    free(json);
}

/* The instance for the run's words: the mark of a launcher running, every
 * launcher's, as the original's every instance keeps its mutex, and a
 * hand-over's channel of its own, as the original marks every client's log
 * window IsBrowser; but for a dedicated server (-server), which takes no
 * line a second start hands on, as the original's, whose log window is
 * never IsBrowser: the mark alone. Taken anew at a relaunch, as the
 * original's relaunched DeusEx.exe is a new instance, its log window the
 * newest: the new one before the old goes, so the mark never lapses, and
 * the old kept where no new one can be had. */
static void hold_instance(dxl_run *r) {
    int server = dxl_cmd_param(r->words, "server");
    char *id = dxl_session_instance_id(&r->session);
    dxl_instance *now = server ? dxl_instance_acquire_lock(id) : dxl_instance_acquire(id);
    if (now) {
        dxl_instance_release(r->instance);
        r->instance = now;
    }
    free(id);
}

/* An end with no game after it, as the original's every end but a crash
 * and its CD prompt (dx-reverse-info/launch-flow.md, Exit paths): a quit on
 * a screen, -consolecommand=, -testrendev=, a stop before the game take
 * Running.ini away; not while another launcher is live, whose it may be. */
static void end_without_game(dxl_run *r) {
    if (!r->sentinel.path || !dxl_sentinel_exists(&r->sentinel) || other_instance(r)) return;
    dxl_sentinel_remove(&r->sentinel);
    dxl_log("Running.ini taken away: an end with no game");
}

/* DXController (core/dxcontroller.h): what a start wrote for it taken back,
 * the profile as the player keeps it -- as the run begins, and after each
 * game. Said only where it fails. */
static void dxc_place(dxl_run *r, const dxl_engine_version *v, dxl_dxc_place *w) {
    dxl_session *s = &r->session;
    *w = (dxl_dxc_place){ r->config, &s->profile, s->data_dir, s->xdg.data, s->install.system_dir,
                          v && dxl_engine_has(v, DXL_DXC_FEATURE) };
}

/* Another launcher live, or a game a killed one left (a start with one of
 * the original's words that pass the hand-over by: -server, NewWindow):
 * its game may be this profile's, holding the inis it writes back whole at
 * its end, the mod's in them. Neither the undo nor the wiring then: what
 * this profile holds is left to the next start with no other. */
static int dxc_shared(dxl_run *r) {
    if (!other_instance(r)) return 0;
    dxl_log("DXController: the profile left as it is: another launcher, or its game, runs");
    return 1;
}

static void dxc_rest(dxl_run *r) {
    dxl_dxc_place w;
    dxl_err e;
    if (!r->config || !dxl_profile_exists(&r->session.profile) || dxc_shared(r)) return;
    dxc_place(r, NULL, &w);
    if (dxl_dxc_rest(&w, &e) < 0)
        dxl_log("warning: DXController's changes could not be taken back: %s", dxl_err_msg(&e));
}

/* Saved, FirstRun raised, the sentinel made: after the screens, before the
 * game, in the original's order (dx-reverse-info/launch-flow.md section
 * 5). DXController's first, which the inis' save writes. */
static void commit(dxl_run *r, atomic_int *stop, const dxl_engine_version *v) {
    dxl_err e;
    antialias_check(r, stop);
    dxl_dxc_place w = { 0 };
    int dxc = 0;
    if (!dxc_shared(r)) {
        char why[600];
        dxc_place(r, v, &w);
        dxc = dxl_dxc_start(&w, dxl_dxc_multiplayer(r->url, r->words), why, sizeof why);
        if (dxc == DXL_DXC_MULTIPLAYER) dxl_log("DXController: off for this game, a multiplayer one");
        if (why[0]) dxl_log("warning: %s", why);
    }
    /* The engine's own sections whole before it runs, a profile made by an
     * earlier launcher's too (core/engine_sections.h). */
    if (dxl_engine_sections_seed(dxl_config_ini(r->config)) > 0) dxl_log("the engine's sections seeded");
    /* A profile an earlier launcher made holds its folders' names as UTF-8,
     * which the engine reads a byte a character, another folder (bugs.md
     * LCORE.7): made their text again, written as the engine reads it. */
    dxl_ini *sys = dxl_config_ini(r->config);
    size_t healed = dxl_ini_undo_utf8(sys, "Core.System", "SavePath") + dxl_ini_undo_utf8(sys, "Core.System", "CachePath") +
                    dxl_ini_undo_utf8(sys, "Core.System", "Paths");
    if (healed) dxl_log("%d folder(s) an earlier launcher wrote as UTF-8 written as the engine reads them", (int)healed);
    /* Full screen whatever the profile's ini says: the console's screen is
     * the TV, the game's alone (ports/xbox360/README.md). */
    if (!dxl_ini_get_bool(dxl_config_ini(r->config), "Engine.DXEngineClient", "StartupFullscreen", 0)) {
        dxl_ini_set(dxl_config_ini(r->config), "Engine.DXEngineClient", "StartupFullscreen", "True");
        dxl_log("full screen: the console shows nothing else");
    }
    if (dxl_sentinel_create(&r->sentinel, &e) != 0) dxl_log("warning: %s", dxl_err_msg(&e));
    if (dxl_lastrun_clear(r->session.profile.state_dir) != 0)
        dxl_log("warning: the run before's LastRun.ini could not be taken away");
    dxl_config_clamp_first_run(r->config, r->decision.effective_first_run);
    int saved = dxl_config_save(r->config, &e) == 0;
    if (!saved) dxl_log("warning: %s", dxl_err_msg(&e));
    /* The engine's pad in the mod's mode only with the mod's console saved:
     * not saved, the stock console plays with the engine's own pad. */
    if (dxc == 1) {
        if (!saved) dxl_log("warning: DXController: the inis not saved, the engine's pad left in its own mode");
        if (dxl_dxc_pad(&w, saved, &e) != 0)
            dxl_log("warning: Settings.json could not be written for DXController's pad: %s", dxl_err_msg(&e));
    }
    if (dxl_session_save(&r->session, &e) != 0) dxl_log("warning: %s", dxl_err_msg(&e));
}

/* The command for the log, a server's password's characters as '*': all of
 * them, to its word's end, a space or a quote among them included. */
static char *shown_line(char *const *argv) {
    size_t n = 0;
    while (argv[n]) n++;
    char **shown = dxl_xmalloc((n + 1) * sizeof *shown);
    for (size_t i = 0; i < n; i++) {
        shown[i] = dxl_xstrdup(argv[i]);
        char *pw = strstr(shown[i], "?password=");
        if (pw)
            for (pw += 10; *pw; pw++) *pw = '*';
    }
    shown[n] = NULL;
    char *line = dxl_argv_quoted(shown);
    for (size_t i = 0; i < n; i++) free(shown[i]);
    free(shown);
    return line;
}

/* A server to join named by a host with no dot ("localhost", a machine's
 * name): the engine's URL takes the text before a ':' with no '.' before it
 * for a protocol, and a host only with a '.', as the original's does
 * (dx-reverse-info's network.md, Addresses), so the name is looked up here
 * and the engine handed its address. -1, with why, when it is not found. */
static int join_address(dxl_run *r, const atomic_int *stop, char *why, size_t size) {
    size_t n = strcspn(r->url, ":?#/");
    char host[256], address[64];
    if (r->url[n] != ':' || !n || n >= sizeof host) return 0;
    memcpy(host, r->url, n);
    host[n] = '\0';
    if (strchr(host, '.') || !dxl_server_host_ok(host)) return 0;
    dxl_err e;
    if (dxl_net_resolve(host, address, sizeof address, RESOLVE_TIMEOUT_MS, stop, &e) != 0) {
        snprintf(why, size, "the server's name %.64s was not found: %.140s", host, dxl_err_msg(&e));
        return -1;
    }
    size_t a = strlen(address), rest = strlen(r->url + n);
    if (a + rest >= sizeof r->url) return 0;
    memmove(r->url + a, r->url + n, rest + 1);
    memcpy(r->url, address, a);
    dxl_log("play: the server's name %s is %s", host, address);
    return 0;
}

/* Home again after a clean end unless the player says not: a console's,
 * where leaving the launcher leaves for the dashboard; else not, as the
 * original's launcher ends with its game. */
#ifdef DXL_HANDBACK
#define RETURN_AFTER_PLAYING 1
#else
#define RETURN_AFTER_PLAYING 0
#endif

/* Home whose window does not open is taken for none and the game played
 * (bugs.md D.94), but on a console: the game's end starts the launcher
 * again, Home due again, and the two would take turns with no way out but
 * the console's own. */
#ifdef DXL_HANDBACK
#define HOME_MUST_SHOW 1
#else
#define HOME_MUST_SHOW 0
#endif

#ifdef DXL_HANDBACK
/* A console's (port.cmake's DXL_HANDBACK, the note's path: the Xbox 360's):
 * the game is a title of its own, which this one ends to start
 * (platform/xbox360/process.c), so a run's end is the next start's. The
 * note, written as the game is handed over, names its profile, its log and
 * its start; the next start reads it with the game's hand-back and ends the
 * run as dxl_play's return would (dxl_run_main). */
#define HANDBACK_MAX 1024

/* A start that found a hand-over's note or a game's hand-back: its lines
 * go after the launcher's log of the game's start, not in its place */
static int handover_seen;

static void handover_note(const dxl_run *r, const char *log) {
    char note[PATH_MAX + 512];
    /* Where it started, a server's password left out, as the last run's
     * record leaves it out: the note stays on the drive if the game never
     * hands back */
    const char *pw = strstr(r->url, "?password=");
    int n = snprintf(note, sizeof note, "[Handover]\nProfile=%s\nLog=%s\nUrl=%.*s\n", r->session.profile.id,
                     log ? log : "", pw ? (int)(pw - r->url) : (int)strlen(r->url), r->url);
    char *dir = dxl_path_dirname(DXL_HANDBACK);
    dxl_path_mkdirs(dir);
    free(dir);
    dxl_err e;
    if (n < 0 || (size_t)n >= sizeof note || dxl_fs_write_atomic(DXL_HANDBACK, note, (size_t)n, &e) != 0)
        dxl_log("warning: no hand-over note: the game's end will go unrecorded");
}

/* A start after a handed-over game, the note there: its log kept where the
 * launcher keeps a game's (the note's Log), from the engine's title's own
 * (port.cmake's DXL_GAME_LOG), and the note removed, so that a later start
 * is none. With the game's hand-back too, it is the game's end: the
 * hand-back as dxl_play's result, the note's profile and start, 1. A game
 * that never handed back -- a crash, the console turned off -- left
 * Running.ini, which Recovery shows that log for: 0. */
static int handed_back(dxl_play_result *played, char *profile, size_t psize, char *log, size_t lsize, char *url,
                       size_t usize) {
    char back[HANDBACK_MAX];
    int has_back = dxl_game_handback(back, sizeof back) != 0;
    dxl_ini *note = dxl_ini_load_utf8(DXL_HANDBACK, NULL);
    handover_seen = has_back || note != NULL;
    if (profile && psize) profile[0] = '\0';
    if (log && lsize) log[0] = '\0';
    if (note) {
        const char *v;
        char kept_log[PATH_MAX];
        snprintf(kept_log, sizeof kept_log, "%s", (v = dxl_ini_get(note, "Handover", "Log")) ? v : "");
        if (has_back) {
            snprintf(profile, psize, "%s", (v = dxl_ini_get(note, "Handover", "Profile")) ? v : "");
            snprintf(url, usize, "%s", (v = dxl_ini_get(note, "Handover", "Url")) ? v : "");
            snprintf(log, lsize, "%s", kept_log);
        }
        dxl_ini_free(note);
        remove(DXL_HANDBACK);
        dxl_err e;
        if (kept_log[0] && dxl_path_copy(DXL_GAME_LOG, kept_log, &e) != 0)
            dxl_log("warning: the game's log not kept: %s", dxl_err_msg(&e));
    } else if (has_back) {
        /* The note was not written (a full drive): the game's end is still
         * one, recorded for the profile in use, its log and start unknown,
         * where passing it over left Running.ini and a clean game's end on
         * Recovery */
        dxl_log("a game's hand-back with no note of its start: its end the profile in use's");
    }
    if (!has_back) {
        if (handover_seen) dxl_log("the last game handed nothing back: Running.ini says how it went");
        return 0;
    }
    memset(played, 0, sizeof *played);
    played->started = 1;
    played->status = -1;
    for (char *line = back; line && *line;) {
        char *end = strchr(line, '\n');
        if (end) *end = '\0';
        if (!strcmp(line, "hello")) played->hello = 1;
        else if (!strcmp(line, "ready")) played->ready = 1;
        else if (!strncmp(line, "relaunch ", 9)) {
            free(played->relaunch);
            played->relaunch = dxl_xstrdup(line + 9);
        } else if (!strncmp(line, "status ", 7)) played->status = atoi(line + 7);
        line = end ? end + 1 : NULL;
    }
    played->clean = played->status == 0 && played->ready;
    if (!played->clean) {
        free(played->relaunch);
        played->relaunch = NULL;
    }
    dxl_log("the game handed back: %d%s", played->status, played->clean ? ", cleanly" : "");
    return 1;
}
#endif

static int recorded(dxl_run *r, char *log);

/* The game, and its end recorded. A stop that came before it -- while the
 * start asked the GPU about anti-aliasing -- starts none: one started and
 * stopped at once ends before its ready, unclean, and Running.ini stays for
 * Recovery (bugs.md LAPP.11). An end with no game instead. */
static int play(dxl_run *r, const dxl_run_ui *ui, atomic_int *stop, const dxl_engine_version *v) {
    if (stop && *stop) {
        dxl_log("stopped before the game started");
        dxl_play_result_free(&r->played);
        memset(&r->played, 0, sizeof r->played);
        r->played.clean = 1;
        end_without_game(r);
        return 0;
    }
    char *log = dxl_lastrun_rotate(r->session.profile.logs_dir);
    char why[sizeof r->played.error];
    char **argv = join_address(r, stop, why, sizeof why) == 0 ? engine_argv(r) : NULL;
    if (argv) {
        char *line = shown_line(argv);
        dxl_log("starting the game: %s", line);
        free(line);
    }
    dxl_play_request req = {
        .argv = argv,
        .env = engine_env(r),
        .workdir = r->session.install.system_dir,
        .log_path = log,
        .instance = r->instance,
        .open_link = dxl_engine_has(v, "open-link"),
        .mark = dxl_engine_has(v, "launcher-mark"),
        .stop = stop,
    };
    if (ui && ui->before_play) ui->before_play(ui->ctx, r);
    dxl_play_result_free(&r->played);
    if (argv) {
#ifdef DXL_HANDBACK
        handover_note(r, log);
#endif
        dxl_play(&req, &r->played);
#ifdef DXL_HANDBACK
        /* Back here, the game was not handed over (its words too many, its
         * title not there): no game's note left for the next start to take
         * for one that never handed back, an older game's log with it */
        if (!r->played.started) remove(DXL_HANDBACK);
#endif
    } else {
        /* No game: why, as a start that failed says it. */
        memset(&r->played, 0, sizeof r->played);
        snprintf(r->played.error, sizeof r->played.error, "%s", why);
        dxl_log("play: %s", why);
    }
    if (ui && ui->after_play) ui->after_play(ui->ctx, r);
    dxl_argv_free(argv);
    return recorded(r, log);
}

/* The game's end recorded: the last run, from its result and its log, and
 * Running.ini removed at a clean end; log freed. */
static int recorded(dxl_run *r, char *log) {
    dxl_lastrun *last = &r->last;
    memset(last, 0, sizeof *last);
    last->known = 1;
    last->ended = (long long)time(NULL);
    last->status = r->played.started ? r->played.status : 127;
    last->signal = r->played.signal;
    last->ready = r->played.ready;
    last->clean = r->played.clean;
    last->stopped = r->played.stopped;
    last->killed = r->played.killed;
    /* Where it started, a server's password left out. */
    const char *pw = strstr(r->url, "?password=");
    snprintf(last->start, sizeof last->start, "%.*s", pw ? (int)(pw - r->url) : (int)strlen(r->url), r->url);
    if (!r->played.started) {
        snprintf(last->error, sizeof last->error, "%s", r->played.error);
    } else {
        dxl_lastrun_error_line(log, last->error, sizeof last->error);
        if (dxl_lastrun_fallback_line(log, last->fallback, sizeof last->fallback))
            dxl_log("renderer: %s", last->fallback);
        if (dxl_lastrun_audio_line(log, last->audio, sizeof last->audio))
            dxl_log("sound: the audio device did not start, the game played silent: %s", last->audio);
    }
    dxl_err e;
    if (dxl_lastrun_save(last, r->session.profile.state_dir, &e) != 0) dxl_log("warning: %s", dxl_err_msg(&e));
    free(log);

    if (r->played.clean) dxl_sentinel_remove(&r->sentinel);
    else dxl_log("not a clean end: Running.ini stays for the next start");
    return last->status;
}

int dxl_run_main(int argc, char **argv, const dxl_run_ui *ui, atomic_int *stop) {
    dxl_run *r = dxl_xmalloc(sizeof *r);
    memset(r, 0, sizeof *r);
    int rc = 0;
    dxl_err e;
    if (dxl_run_parse(argc, argv, &r->opt, &r->words, &e) != 0) {
        fprintf(stderr, "%s\n", dxl_err_msg(&e));
        free(r);
        return DXL_RUN_EXIT_USAGE;
    }
    if (r->opt.refused) {
        char shown[128];
        dxl_text_no_controls(r->opt.refused, shown, sizeof shown);
        fprintf(stderr, "%s is no link to a server: passed over\n", shown);
    }
    if (r->opt.mod && !r->opt.import_only) {
        fprintf(stderr, "--mod makes a mod's profile, with --import\n");
        free(r->words);
        free(r);
        return DXL_RUN_EXIT_USAGE;
    }
#ifdef DXL_HANDBACK
    /* A handed-over game's end (handed_back): its profile opened, the one
     * played, whatever profile DXLauncher.args names, so that its end and
     * its Running.ini are that profile's; its end recorded and taken as a
     * game's end at the loop's first turn (6. The end) */
    static char handed_profile[128];
    char handed_log[PATH_MAX];
    int resuming = handed_back(&r->played, handed_profile, sizeof handed_profile, handed_log, sizeof handed_log,
                               r->url, sizeof r->url);
    const char *args_profile = NULL;
    if (resuming && handed_profile[0]) {
        if (r->opt.profile && strcmp(r->opt.profile, handed_profile) != 0) args_profile = r->opt.profile;
        r->opt.profile = handed_profile;
    }
#endif
    if (dxl_session_open(&r->session, r->opt.profile, &e) != 0) {
        fprintf(stderr, "%s\n", dxl_err_msg(&e));
        rc = DXL_RUN_EXIT_NOGAME;
        goto done;
    }
    char *id = dxl_session_instance_id(&r->session);

    /* 1. Forwarding, before anything is written. */
    dxl_policy_input pre = { .cmdline = r->words };
    dxl_decision first;
    dxl_policy_decide(&pre, &first);
    int busy = dxl_instance_other_running(NULL, id);
    /* The line, and the link's server the one running takes too, first, as
     * a URL is the original's first word. */
    size_t handed_size = strlen(r->words) + (r->opt.join ? strlen(r->opt.join) : 0) + 2;
    char *handed = dxl_xmalloc(handed_size);
    snprintf(handed, handed_size, "%s%s%s", r->opt.join ? r->opt.join : "", r->opt.join && r->words[0] ? " " : "",
             r->words);
    int forwarded = !r->opt.dry && !r->opt.print_command && !r->opt.import_only && !first.skip_handoff && busy &&
                    dxl_instance_forward(id, handed, HANDOFF_TIMEOUT_MS, &e) == 0;
    free(handed);
    if (forwarded) {
        fprintf(stderr, "the launcher already running took this command line\n");
        free(id);
        goto done;
    }
#ifdef DXL_HANDBACK
    /* A game's end is this start's: after the log of its start */
    open_log(r, busy || handover_seen);
    if (resuming)
        dxl_log("the game handed back: %d%s", r->played.status, r->played.clean ? ", cleanly" : "");
    if (args_profile)
        dxl_log("the profile played, %s, opened: --profile=%s passed over at a hand-back", handed_profile,
                args_profile);
#else
    open_log(r, busy);
#endif
    dxl_log("Init: command line: %s", r->words);
    /* A game that would have taken the line still plays, but no launcher
     * took it: its own was killed, the game holding the mark (bugs.md
     * D.95), or the hand-over failed. No Recovery, whose Running.ini is
     * that game's, and no second game beside it: the start ends saying so. */
    if (busy && !r->opt.dry && !r->opt.print_command && !r->opt.import_only && !first.skip_handoff &&
        dxl_instance_game_playing(id)) {
        stop_with(r, "The game is still running, and no launcher took this command line to hand it on. Quit the "
                     "game (or end its DXEngine process), then start again.");
        rc = DXL_RUN_EXIT_PLAYING;
        free(id);
        goto done;
    }
    if (!r->opt.dry && !r->opt.print_command) hold_instance(r);
    free(id);

    /* 2. The profile, and its install. */
    if (r->opt.mod && dxl_profile_exists(&r->session.profile)) {
        stop_with(r, "profile %s is made already: --mod makes a new one, --profile=<id> naming it",
                  r->session.profile.id);
        rc = DXL_RUN_EXIT_USAGE;
        goto done;
    }
    if (!dxl_profile_exists(&r->session.profile)) {
        if (r->opt.dry || r->opt.print_command) {
            if (r->opt.game) dxl_install_check(r->opt.game, &r->session.install);
        } else if ((rc = first_run(r, ui, stop)) != 0) {
            if (rc < 0) rc = 0;   /* the player quit */
            goto done;
        }
    } else if (r->opt.game && !r->opt.dry && !r->opt.print_command) {
        if ((rc = repoint(r)) != 0) goto done;
    }
    if (r->opt.import_only) {
        if (dxl_session_save(&r->session, &e) != 0) {
            /* launcher.ini without the install the profile names: not made. */
            stop_with(r, "%s", dxl_err_msg(&e));
            rc = DXL_RUN_EXIT_NOGAME;
            goto done;
        }
        printf("profile %s made from %s\n", r->session.profile.id,
               r->session.install.root ? r->session.install.root : r->opt.game);
        goto done;
    }
    if (dxl_profile_exists(&r->session.profile) && dxl_session_check_install(&r->session) != 0 && !r->opt.dry) {
        if (ui && ui->view && !r->opt.print_command) {
            dxl_log("profile %s: its install is not there to play (%s)", r->session.profile.id,
                    r->session.install.problem);
            int v = ui->view(ui->ctx, r, DXL_VIEW_INSTALL);
            if (v == DXL_VIEW_UNANSWERED) rc = unanswered(r, stop, DXL_VIEW_INSTALL);
            if (v <= 0) goto done;
        }
        if (dxl_session_check_install(&r->session) != 0) {
            const dxl_install *in = &r->session.install;
            stop_with(r, "profile %s has no install to play%s%s%s%s", r->session.profile.id,
                      in->root ? " at " : "", in->root ? in->root : "", in->problem[0] ? ": " : "", in->problem);
            rc = DXL_RUN_EXIT_NOGAME;
            goto done;
        }
    }
    /* The profile's: a first run's name change made its sentinel already
     * (dxl_run_use_profile). */
    if (r->sentinel.path) dxl_sentinel_free(&r->sentinel);
    dxl_sentinel_init(&r->sentinel, r->session.profile.state_dir);
    dxl_lastrun_load(&r->last, r->session.profile.state_dir);
    if (dxl_profile_exists(&r->session.profile)) r->config = open_config(r);
    /* A start a kill cut short left DXController's changes: back as the
     * player keeps the profile before any screen shows it. */
    if (!r->opt.dry && !r->opt.print_command) dxc_rest(r);

    if (!dxl_profile_exists(&r->session.profile)) r->view = DXL_VIEW_FIRST_RUN;
    /* A screen the player has just answered with Play: none again for this
     * game, though its Running.ini is still there. Home whose window did
     * not open: none again either, the run's end after the game, as
     * --play's. */
    int answered = 0, back_home = 0, home_unshown = 0;
    for (;;) {
#ifdef DXL_HANDBACK
        if (resuming) {
            resuming = 0;
            rc = recorded(r, dxl_xstrdup(handed_log));
            goto handed;
        }
#endif
        /* 3. The decision. */
        if (r->config) decide(r);
        r->relaunched = 0;
        if (answered) r->view = DXL_VIEW_NONE;
        if (back_home) r->view = DXL_VIEW_HOME;
        answered = back_home = 0;
        if (r->opt.dry) {
            dry_run(r);
            goto done;
        }
        if (r->opt.print_command) {
            if (!r->session.install.ok) {
                fprintf(stderr, "no install to play: %s\n", r->session.install.problem);
                rc = DXL_RUN_EXIT_NOGAME;
            } else {
                print_command(r);
            }
            goto done;
        }
        if (r->decision.action == DXL_ACTION_CONSOLE_CMD) {
            dxl_log("Executing console command %s", r->decision.console_command);
            end_without_game(r);
            goto done;
        }
        if (r->decision.action == DXL_ACTION_TEST_RENDEV) {
            fprintf(stderr, "-testrendev: the renderers this machine runs are dxl-cli --probe's\n");
            end_without_game(r);
            goto done;
        }
        if (r->view != DXL_VIEW_NONE) {
            if (ui && ui->view) {
                int v = ui->view(ui->ctx, r, r->view);
                if (v == DXL_VIEW_UNANSWERED && r->view == DXL_VIEW_HOME && !(stop && *stop) && !HOME_MUST_SHOW) {
                    /* Home is only a way to play: one whose window does not
                     * open (why, logged as it failed) is taken for none,
                     * and the game played, as --play plays it (bugs.md
                     * D.94). A screen that must be seen first is not. */
                    dxl_log("Home: no window to show it: played, as --play plays");
                    home_unshown = 1;
                } else if (v <= 0) {
                    if (dxl_session_save(&r->session, &e) != 0) dxl_log("warning: %s", dxl_err_msg(&e));
                    if (v == DXL_VIEW_UNANSWERED) rc = unanswered(r, stop, r->view);
                    else end_without_game(r);
                    goto done;
                }
            } else if (r->view != DXL_VIEW_HOME) {
                say_view(r, r->view);
                rc = DXL_RUN_EXIT_SCREEN;
                goto done;
            }
        }

        /* A link's server, when no screen asked about it first nor chose
         * another start: joined. */
        char link[256];
        if (r->opt.join && !r->url[0] && dxl_server_link(r->opt.join, link, sizeof link)) {
            snprintf(r->url, sizeof r->url, "%s", link);
            dxl_log("play: joining %s, a link's", link);
        }
        r->opt.join = NULL;

        /* A mod's profile plays only while its mod is there: with a window,
         * Home again, which says so. */
        const char *mod_dir = dxl_profile_get(&r->session.profile, "Mod");
        dxl_mod mod;
        if (mod_dir && *mod_dir) {
            if (dxl_mod_check(mod_dir, &mod, &e) != 0) {
                dxl_log("profile %s: its mod is not there to play: %s", r->session.profile.id, dxl_err_msg(&e));
                if (ui && ui->view && !home_unshown) {
                    /* No game: its start and its run's own words as after one. */
                    r->url[0] = '\0';
                    if (ui->after_play) ui->after_play(ui->ctx, r);
                    back_home = 1;
                    continue;
                }
                stop_with(r, "profile %s's mod is not there to play: %s", r->session.profile.id, dxl_err_msg(&e));
                rc = DXL_RUN_EXIT_NOGAME;
                goto done;
            }
            dxl_mod_free(&mod);
        }

        /* 4 and 5. */
        dxl_engine_version v;
        if (check_engine(r, &v) != 0) {
            rc = DXL_RUN_EXIT_NOGAME;
            goto done;
        }
        /* A save to start on only with an engine that starts on one: to an
         * older one a bare ?loadgame is a map it cannot load. */
        if (!strncmp(r->url, "?loadgame=", 10) && !dxl_engine_has(&v, "loadgame-url")) {
            dxl_log("engine: no loadgame-url feature: the game's own start, not %s", r->url);
            r->url[0] = '\0';
        }
        device_check(r, &v);
        commit(r, stop, &v);
        rc = play(r, ui, stop, &v);
#ifdef DXL_HANDBACK
    handed:
#endif
        r->url[0] = '\0';
        /* The inis as the engine left them: it writes them whole at a clean
         * end, the game's own changes in them. */
        if (r->config) dxl_config_reload(r->config);
        dxc_rest(r);

        /* 6. The end. */
        if (!r->played.clean) {
            char line[600];
            dxl_lastrun_describe(&r->last, line, sizeof line);
            fprintf(stderr, "The game did not end cleanly: %s.\n", line);
            /* Stopped: no Recovery now, its Running.ini the next start's. */
            if (ui && ui->view && !(stop && *stop)) {
                r->view = DXL_VIEW_RECOVERY;
                int answer = ui->view(ui->ctx, r, DXL_VIEW_RECOVERY);
                if (answer > 0) {
                    answered = 1;
                    continue;
                }
                if (answer == 0) end_without_game(r);
            } else {
                char *log = dxl_path_join(r->session.profile.logs_dir, DXL_LASTRUN_LOG);
                fprintf(stderr, "Its log: %s\n", log);
                free(log);
            }
            if (rc == 0) rc = 1;
            goto done;
        }
        if (r->played.relaunch) {
            /* The original's RELAUNCH starts DeusEx.exe again with the line:
             * a dedicated server (-server), the renderer page
             * (-changevideo); decided again here, in this process. */
            dxl_log("relaunch: %s", r->played.relaunch);
            free(r->words);
            r->words = dxl_xstrdup(r->played.relaunch);
            r->relaunched = 1;
            /* The inis its words name, the profile's with no INI= in them,
             * as the engine started on them reads: the original's
             * relaunched DeusEx.exe takes the rest of the line alone. */
            dxl_config_free(r->config);
            r->config = open_config(r);
            if (r->instance) hold_instance(r);
            continue;
        }
        /* Back to Home after a clean end, when the player asked for it:
         * Home whatever the line asks for (-safe, -changevideo), where Home
         * is shown at all. */
        if (ui && ui->view && !home_unshown && home_wanted(r) &&
            dxl_ini_get_bool(r->session.ini, "Launcher", "ReturnAfterPlaying", RETURN_AFTER_PLAYING)) {
            dxl_log("back to Home after playing");
            back_home = 1;
            continue;
        }
        break;
    }

done:
    if (r->message[0] && !r->opt.dry) {
        fprintf(stderr, "%s\n", r->message);
        if (ui && ui->stopped) ui->stopped(ui->ctx, r, r->message);
    }
    dxl_log("Exit (%d)", rc);
    dxl_log_close();
    if (r->instance) dxl_instance_release(r->instance);
    dxl_config_free(r->config);
    if (r->sentinel.path) dxl_sentinel_free(&r->sentinel);
    dxl_play_result_free(&r->played);
    dxl_session_close(&r->session);
    free(r->words);
    free(r);
    return rc;
}
