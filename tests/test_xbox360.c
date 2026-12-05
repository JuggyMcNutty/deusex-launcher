/* The Xbox 360's code paths on the host: the core and the app built again
 * with the console's macros (ports/xbox360/port.cmake), their paths in this
 * build's folder (tests/CMakeLists.txt, X360_DIR), and the files that hold
 * them built in here -- src/app/run.c for its static handover_note,
 * handed_back and first_run, src/main.c (its main renamed) for args_file,
 * src/platform/xbox360/process.c for launch_data -- as test_cli.c builds in
 * cli_main.c. xsdk's two calls are this file's (tests/xbox360/xsdk/xam.h):
 * a launch recorded, not made, and the launch data a start was given.
 *
 *   DXL_HANDBACK      the hand-over note, the hand-back read as a game's end,
 *                     the run resumed from it, its end the profile played's
 *   DXL_ENGINE_PADS   the pad mappings put in a file, not a word
 *   launch_data       the engine's words, and the launch data's limit
 *   DXL_NAME_MAX      a profile's id held to FATX's 42 characters
 *   DXL_DXC_ALWAYS    DXController on whatever profile.ini says
 *   DXL_GAME_FOLDER   the first start's profile made from the Game folder,
 *                     the Game and Mods folders made
 *   DXL_MODS_FOLDER   the mods found in the Mods folder
 *   DXL_ARGS_FILE     the launcher's words from its file
 *   DXL_NO_MSAA       anti-aliasing Off: the row's default, a preset's */
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdatomic.h>

#include "app/run.c"
#include "platform/xbox360/process.c"
#define main dxl_launcher_main
#include "main.c"
#undef main

#include "test.h"
#include "scratch.h"
#include "core/json.h"

#include <stdint.h>

/* ---- xsdk's calls, and the window's, which no test opens --------------- */

static char launched_path[256], launched_data[2048], given_data[2048];
static size_t launched_size, given_size;
static int launches;

int xsdk_launch(const char *path, const void *data, size_t size_bytes) {
    launches++;
    snprintf(launched_path, sizeof launched_path, "%s", path);
    launched_size = size_bytes < sizeof launched_data ? size_bytes : sizeof launched_data - 1;
    memcpy(launched_data, data, launched_size);
    launched_data[launched_size] = '\0';
    errno = ENOENT;
    return -1;
}

size_t xsdk_launch_data(void *buffer, size_t size_bytes) {
    size_t n = given_size < size_bytes ? given_size : size_bytes;
    memcpy(buffer, given_data, n);
    return n;
}

static void given(const char *data) {
    snprintf(given_data, sizeof given_data, "%s", data);
    given_size = strlen(given_data);
}

dxl_window *dxl_window_new(const char *version, atomic_int *stop_flag) { return NULL; }
void dxl_window_free(dxl_window *w) {}
void dxl_window_ui(dxl_window *w, dxl_run_ui *ui) { memset(ui, 0, sizeof *ui); }
void dxl_window_wake(void) {}

/* ---- a game in the Game folder, and the launcher's home --------------- */

static char *home;

/* A package's header alone, of version 68, its GUID (test_install.c's). */
static void write_package(const char *g, const char *rel, const uint32_t guid[4]) {
    uint32_t words[15] = { 0x9E2A83C1u, 68, 1, 0, 0, 0, 0, 0, 0, guid[0], guid[1], guid[2], guid[3], 0, 0 };
    unsigned char b[sizeof words];
    for (size_t i = 0; i < sizeof words / sizeof *words; i++)
        for (int k = 0; k < 4; k++) b[i * 4 + k] = (unsigned char)(words[i] >> (8 * k));
    char *p = scratch_path(g, rel);
    FILE *f = fopen(p, "wb");
    if (f) { fwrite(b, 1, sizeof b, f); fclose(f); }
    free(p);
}

/* What an install is to the launcher and its import, written for the test:
 * an exe of no hash the engine knows beside 1112fm's packages, so a game by
 * its packages (core/install.c), and the lines of each file the import
 * reads. Nothing of the game's. */
static void write_game(const char *g) {
    static const uint32_t core[4] = { 0xBFC9A4E4u, 0x44E3B749u, 0xB688A995u, 0x29BD75C1u };
    static const uint32_t engine[4] = { 0x51EA2E91u, 0x4B953003u, 0x5CB94784u, 0xFF411102u };
    static const uint32_t deusex[4] = { 0xCADECA6Bu, 0x4EB3B7FFu, 0x1F0CB592u, 0x21ECCC8Eu };
    dxl_path_mkdirs(g);
    scratch_write(g, "System/DeusEx.exe", "not the game");
    write_package(g, "System/Core.u", core);
    write_package(g, "System/Engine.u", engine);
    write_package(g, "System/DeusEx.u", deusex);
    scratch_write(g, "System/Extension.u", "x");
    scratch_write(g, "System/DeusExUI.u", "x");
    scratch_write(g, "System/Default.ini",
                  "[URL]\r\nLocalMap=DX.dx\r\n\r\n[Core.System]\r\nSavePath=..\\Save\r\n"
                  "CachePath=..\\Cache\r\nPaths=..\\System\\*.u\r\nPaths=..\\Maps\\*.dx\r\n");
    scratch_write(g, "System/DefUser.ini", "[Engine.Input]\r\nF1=Default\r\n");
    scratch_write(g, "Maps/DX.dx", "map");
}

static dxl_run *new_run(void) {
    dxl_run *r = dxl_xmalloc(sizeof *r);
    memset(r, 0, sizeof *r);
    dxl_err e;
    CHECK_INT(dxl_session_open(&r->session, NULL, &e), 0);
    return r;
}

static void free_run(dxl_run *r) {
    dxl_play_result_free(&r->played);
    dxl_session_close(&r->session);
    free(r);
}

static char *read_file(const char *path) {
    char *text = slurp(path, NULL);
    return text ? text : dxl_xstrdup("");
}

/* ---- DXL_GAME_FOLDER, DXL_NO_MSAA ------------------------------------ */

/* The first start: no game in the Game folder, and no window, the first
 * run's page due; a game there, the profile made from it with no screens.
 * Its quick setup's Enhanced look begins it with anti-aliasing Off. */
static void test_game_folder(void) {
    dxl_run *r = new_run();
    CHECK_INT(dxl_profile_exists(&r->session.profile), 0);
    CHECK_INT(first_run(r, NULL, NULL), DXL_RUN_EXIT_SCREEN);
    CHECK(r->opt.game == NULL);
    /* The two folders made, an app unpacked from a release having neither */
    CHECK_INT(dxl_path_is_dir(DXL_GAME_FOLDER), 1);
    CHECK_INT(dxl_path_is_dir(DXL_MODS_FOLDER), 1);

    write_game(X360_DIR "/Game");
    CHECK_INT(first_run(r, NULL, NULL), 0);
    CHECK_STR(r->opt.game, DXL_GAME_FOLDER);
    CHECK_INT(dxl_profile_exists(&r->session.profile), 1);
    CHECK_INT(dxl_session_check_install(&r->session), 0);
    CHECK_INT(r->session.install.by_packages, 1);

    const dxl_preset *enhanced = NULL;
    for (size_t i = 0; i < dxl_preset_count(); i++)
        if (!strcmp(dxl_preset_at(i)->id, "enhanced")) enhanced = dxl_preset_at(i);
    CHECK(enhanced != NULL);
    dxl_err e;
    CHECK_INT(dxl_session_begin_with(&r->session, enhanced, NULL, &e), 0);
    char *json = dxl_path_join(r->session.profile.engine_dir, "Settings.json");
    dxl_engine_settings *es = dxl_es_open(json, NULL);
    CHECK_STR(dxl_es_choice(es, DXL_ES_ANTIALIAS), "Off");
    CHECK_INT(dxl_es_bool(es, DXL_ES_BLOOM), 1);   /* the preset's own, written */
    dxl_es_free(es);
    free(json);
    free_run(r);
}

/* The rows the console cuts and its defaults: no engine nor game folder to
 * choose, Home again after a game, anti-aliasing Off and held so. */
static void test_settings_rows(void) {
    CHECK(dxl_setting_find("launcher.engine") == NULL);
    CHECK(dxl_setting_find("profile.game") == NULL);
    const dxl_setting *back = dxl_setting_find("launcher.return");
    CHECK(back && !strcmp(back->def, "1"));
    const dxl_setting *aa = dxl_setting_find(DXL_ANTIALIAS_ROW);
    CHECK(aa && !strcmp(aa->def, "Off"));
    CHECK_INT(DXL_PORT_NO_MSAA, 1);
}

/* ---- DXL_NAME_MAX, DXL_DXC_ALWAYS, DXL_MODS_FOLDER -------------------- */

/* A long name's id fits FATX's 42 characters, "-2" and on included. */
static void test_name_max(void) {
    dxl_xdg x;
    CHECK_INT(dxl_xdg_open(&x, NULL), 0);
    const char *name = "A profile with a name that runs well past the forty-two characters FATX takes";
    char id[DXL_PROFILE_ID_MAX + 1];
    CHECK_INT(dxl_profile_new_id(&x, name, id, sizeof id), 0);
    CHECK(strlen(id) <= 42 - 4);
    CHECK(strncmp(id, "a-profile-with-a-name", 21) == 0);
    dxl_profile p;
    CHECK_INT(dxl_profile_open(&p, &x, id, NULL), 0);
    CHECK_INT(dxl_path_mkdirs(p.dir), 0);
    dxl_profile_free(&p);
    char next[DXL_PROFILE_ID_MAX + 1];
    CHECK_INT(dxl_profile_new_id(&x, name, next, sizeof next), 0);
    CHECK(strlen(next) <= 42);
    CHECK(strlen(next) == strlen(id) + 2 && !strcmp(next + strlen(id), "-2"));
    dxl_xdg_free(&x);
}

/* DXController on, whatever a profile brought from a desktop says. */
static void test_dxc_always(void) {
    dxl_run *r = new_run();
    dxl_profile_set(&r->session.profile, DXL_DXC_OPTION, "False");
    CHECK_INT(dxl_dxc_option(&r->session.profile), 1);
    free_run(r);
}

/* The mods a player dropped in the Mods folder beside the titles. */
static void test_mods_folder(void) {
    dxl_run *r = new_run();
    char *dir = dxl_session_mods_dir(&r->session);
    CHECK_STR(dir, DXL_MODS_FOLDER);
    free(dir);
    scratch_write(X360_DIR, "Mods/TheZodiac/System/Zodiac.u", "x");
    scratch_write(X360_DIR, "Mods/NotAMod/readme.txt", "x");
    dxl_mod_list l;
    dxl_session_mods(&r->session, NULL, &l);
    CHECK_INT(l.count, 1);
    if (l.count == 1) {
        CHECK_STR(l.items[0].name, "TheZodiac");
        CHECK_INT(l.items[0].where, DXL_MOD_LAUNCHER);
    }
    dxl_mod_list_free(&l);
    free_run(r);
}

/* ---- DXL_ARGS_FILE ------------------------------------------------------ */

/* The words from DXLauncher.args, one a line, an empty one passed over,
 * --env= setting the variable; the title's name alone with no file. */
static void test_args_file(void) {
    int argc = 0;
    char self[] = "DXLauncher";
    char **argv = args_file(self, &argc);
    CHECK_INT(argc, 1);
    CHECK_STR(argv[0], "DXLauncher");
    CHECK(argv[1] == NULL);

    scratch_write(X360_DIR, "DXLauncher.args", "--profile=one\r\n\n--env=DXE_ARGS_TEST=a=b\n--play\n");
    argv = args_file(self, &argc);
    CHECK_INT(argc, 3);
    if (argc == 3) {
        CHECK_STR(argv[0], "DXLauncher");
        CHECK_STR(argv[1], "--profile=one");
        CHECK_STR(argv[2], "--play");
        CHECK(argv[3] == NULL);
        free(argv[1]);
        free(argv[2]);
    }
    CHECK_STR(getenv("DXE_ARGS_TEST"), "a=b");
    free(argv);
    dxl_env_set("DXE_ARGS_TEST", NULL);
}

/* ---- the launch data, DXL_ENGINE_PADS --------------------------------- */

/* The engine's words, one a line: the DXE_ switches this title was given,
 * the environment's changes, the words, then --return-to; the pads' lines
 * a file of their own; a word or a value of lines refused, and data past
 * the 1,020 bytes a title's launch data holds. */
static void test_launch_data(void) {
    char data[XSDK_LAUNCH_DATA_MAX_BYTES];
    dxl_env_set("DXE_X360_TEST", "7");
    char *argv[] = { "game:/DXEngine.xex", "--no-launcher", "game:/Game", NULL };
    char *env[] = { "DXE_DISPLAY_BACKEND=SDL3", "SDL_GAMECONTROLLERCONFIG=one,a:b0\ntwo,a:b1\n", "UNSET", NULL };
    int n = launch_data(argv, env, data, sizeof data);
    CHECK(n > 0);
    if (n > 0) {
        data[n] = '\0';
        char want[600];
        snprintf(want, sizeof want, "--env=DXE_DISPLAY_BACKEND=SDL3\n--env=SDL_GAMECONTROLLERCONFIG_FILE=%s\n"
                 "--no-launcher\ngame:/Game\n--return-to=game:/DXLauncher.xex\n", DXL_ENGINE_PADS);
        size_t w = strlen(want);
        CHECK((size_t)n >= w && !strcmp(data + n - w, want));
        CHECK(strstr(data, "--env=DXE_X360_TEST=7\n") != NULL);
        CHECK(strstr(data, "UNSET") == NULL);
    }
    char *pads = read_file(DXL_ENGINE_PADS);
    CHECK_STR(pads, "one,a:b0\ntwo,a:b1\n");
    free(pads);
    dxl_env_set("DXE_X360_TEST", NULL);

    char *lines[] = { "game:/DXEngine.xex", "two\nlines", NULL };
    /* A word or a value of lines: refused as that, not as too long */
    CHECK_INT(launch_data(lines, NULL, data, sizeof data), LAUNCH_LINES);
    char *value[] = { "OTHER=two\nlines", NULL };
    CHECK_INT(launch_data(argv, value, data, sizeof data), LAUNCH_LINES);
    {
        dxl_game lg;
        dxl_err le;
        launches = 0;
        CHECK_INT(dxl_game_start_argv(&lg, lines, NULL, NULL, NULL, &le), -1);
        CHECK_INT(launches, 0);
        CHECK(strstr(dxl_err_msg(&le), "line break") != NULL);
    }

    /* The limit: a word that fits, then one that does not with --return-to */
    char word[XSDK_LAUNCH_DATA_MAX_BYTES];
    memset(word, 'w', sizeof word);
    word[900] = '\0';
    char *fits[] = { "game:/DXEngine.xex", word, NULL };
    CHECK(launch_data(fits, NULL, data, sizeof data) > 900);
    word[900] = 'w';
    word[1000] = '\0';
    CHECK_INT(launch_data(fits, NULL, data, sizeof data), -1);

    /* The start: xsdk's launch given the title and that data; past the
     * limit, none, and why */
    dxl_game g;
    dxl_err e;
    launches = 0;
    CHECK_INT(dxl_game_start_argv(&g, fits, NULL, NULL, NULL, &e), -1);
    CHECK_INT(launches, 0);
    CHECK(strstr(dxl_err_msg(&e), "1020 bytes") != NULL);
    CHECK_INT(dxl_game_start_argv(&g, argv, NULL, NULL, NULL, &e), -1);
    CHECK_INT(launches, 1);
    CHECK_STR(launched_path, "game:/DXEngine.xex");
    CHECK_STR(launched_data, "--no-launcher\ngame:/Game\n--return-to=game:/DXLauncher.xex\n");
    CHECK(strstr(dxl_err_msg(&e), "did not start") != NULL);
}

/* An engine's --version, the file beside its title; the GPU's, the
 * console's own probe; nothing else run. */
static void test_capture(void) {
    char out[512];
    int status = -1;
    dxl_err e;
    scratch_write(X360_DIR, "DXEngine.version", "DXEngine x360 (2026-12-03)\nfeatures: userdir\n");
    char *version[] = { X360_DIR "/DXEngine.xex", "--version", NULL };
    CHECK_INT(dxl_run_capture(version, 1000, out, sizeof out, NULL, 0, &status, &e), 0);
    CHECK_STR(out, "DXEngine x360 (2026-12-03)\nfeatures: userdir\n");
    CHECK_INT(status, 0);
    char *probe[] = { "game:/dxl-cli", "--probe", "--ini", NULL };
    CHECK_INT(dxl_run_capture(probe, 1000, out, sizeof out, NULL, 0, &status, &e), 0);
    CHECK(strstr(out, "Xenos (vulkan4xenon)") != NULL);
    char *other[] = { X360_DIR "/DXEngine.xex", "--audit-natives=x", NULL };
    CHECK_INT(dxl_run_capture(other, 1000, out, sizeof out, NULL, 0, &status, &e), -1);
    CHECK(strstr(dxl_err_msg(&e), "one title at a time") != NULL);
}

/* ---- DXL_HANDBACK ------------------------------------------------------- */

/* The note as the game is handed over; a start with the hand-back and the
 * note, the game's end: its status, ready and relaunch, the note's profile,
 * log and start, the engine's log kept there, the note gone; a hand-back
 * with no note, and a note with no hand-back (a crash), none. */
static void test_handback(void) {
    dxl_run *r = new_run();
    char *kept = dxl_xstrdup(X360_DIR "/kept.log");
    /* A server's password is left out of the note */
    snprintf(r->url, sizeof r->url, "10.0.0.2:7790?password=secret");
    handover_note(r, kept);
    char *noted = read_file(DXL_HANDBACK);
    CHECK(noted && strstr(noted, "Url=10.0.0.2:7790\n") != NULL);
    CHECK(noted && strstr(noted, "secret") == NULL);
    free(noted);
    snprintf(r->url, sizeof r->url, "?loadgame=3");
    handover_note(r, kept);
    char *note = read_file(DXL_HANDBACK);
    char want[PATH_MAX + 512];
    snprintf(want, sizeof want, "[Handover]\nProfile=%s\nLog=%s\nUrl=?loadgame=3\n", r->session.profile.id, kept);
    CHECK_STR(note, want);
    free(note);

    /* The engine's title ended cleanly, its log beside it */
    scratch_write(X360_DIR, "DXEngine.log", "the engine's log\n");
    given("hello\nready\nrelaunch -server\nstatus 0\n");
    char buf[HANDBACK_MAX];
    CHECK(dxl_game_handback(buf, sizeof buf) > 0);
    dxl_play_result played;
    memset(&played, 0, sizeof played);
    char profile[128], log[PATH_MAX], url[512];
    CHECK_INT(handed_back(&played, profile, sizeof profile, log, sizeof log, url, sizeof url), 1);
    CHECK_INT(played.started, 1);
    CHECK_INT(played.hello, 1);
    CHECK_INT(played.ready, 1);
    CHECK_INT(played.status, 0);
    CHECK_INT(played.clean, 1);
    CHECK_STR(played.relaunch, "-server");
    CHECK_STR(profile, r->session.profile.id);
    CHECK_STR(log, kept);
    CHECK_STR(url, "?loadgame=3");
    CHECK_INT(dxl_path_exists(DXL_HANDBACK), 0);
    char *copied = read_file(kept);
    CHECK_STR(copied, "the engine's log\n");
    free(copied);
    dxl_play_result_free(&played);

    /* An unclean end: no relaunch taken */
    handover_note(r, kept);
    given("hello\nrelaunch -server\nstatus 3\n");
    CHECK_INT(handed_back(&played, profile, sizeof profile, log, sizeof log, url, sizeof url), 1);
    CHECK_INT(played.status, 3);
    CHECK_INT(played.clean, 0);
    CHECK(played.relaunch == NULL);
    dxl_play_result_free(&played);

    /* A hand-back with no note (the note not written): still the game's
     * end, its profile and log unknown, the profile in use's */
    given("ready\nstatus 0\n");
    CHECK_INT(handed_back(&played, profile, sizeof profile, log, sizeof log, url, sizeof url), 1);
    CHECK_INT(played.clean, 1);
    CHECK_STR(profile, "");
    CHECK_STR(log, "");
    dxl_play_result_free(&played);
    /* Launch data that is no hand-back (no status line): none */
    given("--something\n");
    CHECK_INT(dxl_game_handback(buf, sizeof buf), 0);
    /* A note with no hand-back (the console turned off): the log kept, the
     * note gone, no end */
    handover_note(r, kept);
    remove(kept);
    CHECK_INT(handed_back(&played, profile, sizeof profile, log, sizeof log, url, sizeof url), 0);
    CHECK_INT(dxl_path_exists(DXL_HANDBACK), 0);
    CHECK_INT(dxl_path_exists(kept), 1);
    free(kept);
    free_run(r);
}

/* A start after a game handed back: the run takes it as that game's end at
 * once -- its record written, Running.ini gone -- and, with no window, ends
 * with its status. */
static void test_resume(void) {
    dxl_run *r = new_run();
    CHECK_INT(dxl_profile_exists(&r->session.profile), 1);   /* test_game_folder's */
    char *kept = dxl_path_join(r->session.profile.logs_dir, DXL_LASTRUN_LOG);
    char *state = dxl_xstrdup(r->session.profile.state_dir);
    handover_note(r, kept);
    free_run(r);
    scratch_write(state, "Running.ini", "");
    scratch_write(X360_DIR, "DXEngine.log", "the run's log\n");
    given("hello\nready\nstatus 0\n");
    char *argv[] = { "DXLauncher", NULL };
    CHECK_INT(dxl_run_main(1, argv, NULL, &stop), 0);
    CHECK_INT(dxl_path_exists(DXL_HANDBACK), 0);
    dxl_lastrun last;
    CHECK_INT(dxl_lastrun_load(&last, state), 0);
    CHECK_INT(last.clean, 1);
    CHECK_INT(last.ready, 1);
    CHECK_INT(last.status, 0);
    CHECK(!scratch_exists(state, "Running.ini"));
    char *copied = read_file(kept);
    CHECK_STR(copied, "the run's log\n");
    free(copied);
    free(kept);
    free(state);

    /* DXLauncher.args naming another profile: the end recorded for the
     * profile played, not the args' (a hand-back's own) */
    r = new_run();
    kept = dxl_path_join(r->session.profile.logs_dir, DXL_LASTRUN_LOG);
    state = dxl_xstrdup(r->session.profile.state_dir);
    handover_note(r, kept);
    free_run(r);
    scratch_write(state, "Running.ini", "");
    char *lastrun = dxl_path_join(state, "LastRun.ini");
    remove(lastrun);
    given("hello\nready\nstatus 0\n");
    char *other[] = { "DXLauncher", "--profile=elsewhere", NULL };
    CHECK_INT(dxl_run_main(2, other, NULL, &stop), 0);
    CHECK_INT(dxl_lastrun_load(&last, state), 0);
    CHECK_INT(last.clean, 1);
    CHECK(!scratch_exists(state, "Running.ini"));
    free(lastrun);
    free(kept);
    free(state);
    given("");
}

TEST_MAIN_BEGIN
    dxl_fs_remove_tree(X360_DIR);
    dxl_path_mkdirs(X360_DIR);
    home = dxl_xstrdup(scratch_dir("x360-home"));
    dxl_env_set("DXL_HOME", home);
    RUN(test_settings_rows);
    RUN(test_args_file);
    RUN(test_launch_data);
    RUN(test_capture);
    RUN(test_name_max);
    RUN(test_game_folder);
    RUN(test_dxc_always);
    RUN(test_mods_folder);
    RUN(test_handback);
    RUN(test_resume);
    dxl_env_set("DXL_HOME", NULL);
    if (!dxl_test_failures) {
        scratch_remove(home);
        dxl_fs_remove_tree(X360_DIR);
    }
    free(home);
TEST_MAIN_END
