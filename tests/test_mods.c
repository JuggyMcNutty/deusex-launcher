#include "test.h"
#include "scratch.h"
#include "core/ini.h"
#include "core/mods.h"
#include "core/paths.h"
#include "core/profile.h"
#include "platform/os.h"
#include "platform/fs.h"

#include <unistd.h>

/* A made-up install with made-up mods: GameMod in the game's folder, its
 * ini as such a mod's names it, relative to the game's System; in the
 * launcher's mods folder OutMod, its ini written for it in the game's
 * folder, Renamed, its ini for it under the name it had there, OldName,
 * Linked, a link to Target-1.0 elsewhere, its ini naming it by both,
 * RootSave, its saves its own folder, Picky, two inis of settings, one
 * with its controls, and Bare, with none. Each file the few lines the code
 * reads. */
static char *root;
static char game[300], mods[300], system_dir[320];

static char *at(const char *rel) {
    char *p = dxl_xmalloc(strlen(root) + strlen(rel) + 2);
    sprintf(p, "%s/%s", root, rel);
    return p;
}

static void make_all(void) {
    root = dxl_xstrdup(scratch_dir("mods"));
    snprintf(game, sizeof game, "%s/game", root);
    snprintf(mods, sizeof mods, "%s/home/data/dxlauncher/mods", root);
    snprintf(system_dir, sizeof system_dir, "%s/System", game);
    scratch_write(root, "game/System/DeusEx.exe", "not the game");
    scratch_write(root, "game/System/Core.u", "pkg");
    scratch_write(root, "game/System/DeusEx.ini",
                  "[URL]\r\nClass=DeusEx.JCDentonMale\r\n\r\n[Core.System]\r\nSavePath=..\\Save\r\n"
                  "CachePath=..\\Cache\r\nPaths=..\\System\\*.u\r\nPaths=..\\Maps\\*.dx\r\n"
                  "Paths=..\\Textures\\*.utx\r\n");
    scratch_write(root, "game/System/DefUser.ini", "[Engine.Input]\r\nF1=TheGames\r\n");
    scratch_write(root, "game/System/Shot0001.bmp", "BM");
    scratch_write(root, "game/Save/Save0001/SaveInfo.dxs", "the game's");
    scratch_write(root, "game/Maps/DX.dx", "map");
    scratch_write(root, "game/Textures/CoreTexMetal.utx", "tex");

    /* GameMod: its own ini, named after it, and its controls; another ini
     * with paths, and Default.ini, which lose to it; its own saves. */
    scratch_write(root, "game/GameMod/System/GameMod.u", "pkg");
    scratch_write(root, "game/GameMod/System/GameMod.ini",
                  "[URL]\r\nClass=GameMod.ModPlayer\r\n\r\n[Core.System]\r\nSavePath=..\\GameMod\\Save\r\n"
                  "CachePath=..\\Cache\r\nPaths=..\\GameMod\\System\\*.u\r\nPaths=..\\gamemod\\MAPS\\*.dx\r\n"
                  "Paths=..\\GameMod\\Maps\\Mod_Intro.dx\r\n"
                  "Paths=..\\System\\*.u\r\nPaths=..\\Maps\\*.dx\r\nPaths=..\\HDTP\\System\\*.u\r\n"
                  "Paths=..\\System\\*.u\r\n\r\n[DeusEx.MenuScreenJoinGame]\r\n"
                  "MasterServerAddress=master0.gamespy.com\r\n");
    scratch_write(root, "game/GameMod/System/GameModUser.ini", "[Engine.Input]\r\nF1=TheMods\r\n");
    scratch_write(root, "game/GameMod/System/Another.ini", "[Core.System]\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "game/GameMod/System/Default.ini", "[Core.System]\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "game/GameMod/Maps/Mod_Intro.dx", "map");
    scratch_write(root, "game/GameMod/Save/Save0002/SaveInfo.dxs", "the mod's");
    scratch_write(root, "game/GameMod/Save/Current/Mod_Intro.dxs", "current");
    /* Not mods: a folder of maps, an empty System, and a copy of the game. */
    scratch_write(root, "game/MapPack/Maps/Extra.dx", "map");
    scratch_write(root, "game/Empty/System/Readme.txt", "none");
    scratch_write(root, "game/Copy/System/DeusEx.exe", "a copy");
    scratch_write(root, "game/Copy/System/DeusEx.u", "pkg");

    /* OutMod: no ini named after it, Default.ini its settings, DefUser.ini
     * its controls; its ini names it as it would be in the game's folder. */
    scratch_write(root, "home/data/dxlauncher/mods/OutMod/system/OutMod.U", "pkg");
    scratch_write(root, "home/data/dxlauncher/mods/OutMod/system/Default.ini",
                  "[Core.System]\r\nSavePath=..\\Save\r\nPaths=..\\OutMod\\System\\*.u\r\n"
                  "Paths=..\\outmod\\TEXTURES\\*.utx\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "home/data/dxlauncher/mods/OutMod/system/DefUser.ini", "[Engine.Input]\r\nF1=Out\r\n");
    scratch_write(root, "home/data/dxlauncher/mods/OutMod/Textures/OutTex.utx", "tex");
    /* Renamed: its ini names the folder it had. */
    scratch_write(root, "home/data/dxlauncher/mods/Renamed/System/Renamed.u", "pkg");
    scratch_write(root, "home/data/dxlauncher/mods/Renamed/System/Renamed.ini",
                  "[Core.System]\r\nPaths=..\\OldName\\System\\*.u\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "home/data/dxlauncher/mods/Renamed/Maps/R.dx", "map");
    /* Linked: the player's link to the mod's folder, of another name. */
    scratch_write(root, "elsewhere/Target-1.0/System/Target.u", "pkg");
    scratch_write(root, "elsewhere/Target-1.0/System/Target-1.0.ini",
                  "[Core.System]\r\nSavePath=..\\Target-1.0\\Save\r\nPaths=..\\Linked\\System\\*.u\r\n"
                  "Paths=..\\System\\*.u\r\n");
    scratch_write(root, "elsewhere/Target-1.0/Save/Save0003/SaveInfo.dxs", "linked's");
    char *target = at("elsewhere/Target-1.0"), *link = at("home/data/dxlauncher/mods/Linked");
    if (dxl_fs_link_dir(target, link) != 0) fprintf(stderr, "  could not link %s\n", link);
    free(target);
    free(link);
    /* RootSave: its SavePath its own folder. */
    scratch_write(root, "home/data/dxlauncher/mods/RootSave/System/RootSave.u", "pkg");
    scratch_write(root, "home/data/dxlauncher/mods/RootSave/System/RootSave.ini",
                  "[Core.System]\r\nSavePath=..\\RootSave\r\nPaths=..\\RootSave\\System\\*.u\r\n");
    scratch_write(root, "home/data/dxlauncher/mods/RootSave/Maps/RS.dx", "map");
    /* Picky: a server's ini before its own, which has its controls. */
    scratch_write(root, "home/data/dxlauncher/mods/Picky/System/Picky.u", "pkg");
    scratch_write(root, "home/data/dxlauncher/mods/Picky/System/Aserver.ini", "[Core.System]\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "home/data/dxlauncher/mods/Picky/System/Main.ini", "[Core.System]\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "home/data/dxlauncher/mods/Picky/System/MainUser.ini", "[Engine.Input]\r\n");
    /* Bare: packages and maps, no ini. */
    scratch_write(root, "home/data/dxlauncher/mods/Bare/System/Bare.u", "pkg");
    scratch_write(root, "home/data/dxlauncher/mods/Bare/Maps/Bare.dx", "map");

    /* Laid out as over the game, in folders of their own elsewhere: Overlay,
     * as The Zodiac's, its System, maps in a folder the game has not
     * (OverMaps), Textures; Nested, as GMDX's, its ini in a folder's
     * System, its own System over the game's. */
    scratch_write(root, "more/Overlay/System/Overlay.u", "pkg");
    scratch_write(root, "more/Overlay/System/Overlay.ini",
                  "[Core.System]\r\nPaths=..\\System\\*.u\r\nPaths=..\\OverMaps\\*.dx\r\n"
                  "Paths=..\\Maps\\*.dx\r\nPaths=..\\Textures\\*.utx\r\n");
    scratch_write(root, "more/Overlay/OverMaps/O.dx", "map");
    scratch_write(root, "more/Overlay/Textures/O.utx", "tex");
    scratch_write(root, "more/Nested/System/NestedCon.u", "pkg");
    scratch_write(root, "more/Nested/NestedV9/System/NestedV9.u", "pkg");
    scratch_write(root, "more/Nested/NestedV9/System/nested.ini",
                  "[Core.System]\r\nPaths=..\\NestedV9\\System\\*.u\r\nPaths=..\\System\\*.u\r\n");
    scratch_write(root, "more/Nested/NestedV9/System/nestedUser.ini", "[Engine.Input]\r\nF1=Nested\r\n");
    /* Running from a System of their own, their own Core.dll there, a
     * launcher's <name>Default.ini and <name>DefUser.ini: OwnSys where its
     * paths are written for it, in the game's Mods folder, as
     * Transcended's; FarSys anywhere else. */
    scratch_write(root, "game/Mods/OwnSys/System/Core.dll", "dll");
    scratch_write(root, "game/Mods/OwnSys/System/OwnSys.u", "pkg");
    scratch_write(root, "game/Mods/OwnSys/System/OwnSysDefault.ini",
                  "[Core.System]\r\nSavePath=..\\OSSave\r\nPaths=..\\System\\*.u\r\n"
                  "Paths=..\\Maps\\*.dx\r\nPaths=..\\..\\..\\System\\*.u\r\n"
                  "Paths=..\\..\\Shared\\System\\*.u\r\n");
    scratch_write(root, "game/Mods/OwnSys/System/OwnSysDefUser.ini", "[Engine.Input]\r\nF1=OwnSys\r\n");
    scratch_write(root, "game/Mods/OwnSys/Maps/OS.dx", "map");
    scratch_write(root, "game/Mods/OwnSys/OSSave/Save0004/SaveInfo.dxs", "ownsys's");
    scratch_write(root, "more/FarSys/System/core.DLL", "dll");
    scratch_write(root, "more/FarSys/System/FarSys.u", "pkg");
    scratch_write(root, "more/FarSys/System/FarSys.ini",
                  "[Core.System]\r\nPaths=..\\System\\*.u\r\nPaths=..\\..\\..\\System\\*.u\r\n");
}

static void test_check(void) {
    dxl_mod m;
    dxl_err e;
    char *dir = at("game/GameMod");
    CHECK_INT(dxl_mod_check(dir, &m, &e), 0);
    CHECK_STR(m.dir, dir);
    CHECK_STR(m.name, "GameMod");
    CHECK_INT(m.packages, 1);
    CHECK(m.ini && strstr(m.ini, "/GameMod/System/GameMod.ini"));
    CHECK(m.user_ini && strstr(m.user_ini, "/GameMod/System/GameModUser.ini"));
    dxl_mod_free(&m);
    /* Pointed at by a player: the folder, or its System folder, in any
     * case, for the folder above; a System that is no mod's is none. */
    char *system = at("game/GameMod/System"), *game_system = at("game/System");
    CHECK_INT(dxl_mod_chosen(dir, &m, &e), 0);
    CHECK_STR(m.dir, dir);
    dxl_mod_free(&m);
    CHECK_INT(dxl_mod_check(system, &m, &e), -1);
    CHECK_INT(dxl_mod_chosen(system, &m, &e), 0);
    CHECK_STR(m.dir, dir);
    dxl_mod_free(&m);
    CHECK_INT(dxl_mod_chosen(game_system, &m, &e), -1);
    free(system);
    free(game_system);
    free(dir);

    dir = at("home/data/dxlauncher/mods/OutMod");
    CHECK_INT(dxl_mod_check(dir, &m, &e), 0);
    CHECK(m.system_dir && strstr(m.system_dir, "/OutMod/system"));
    CHECK(m.ini && strstr(m.ini, "/OutMod/system/Default.ini"));
    CHECK(m.user_ini && strstr(m.user_ini, "/OutMod/system/DefUser.ini"));
    dxl_mod_free(&m);
    free(dir);

    dir = at("home/data/dxlauncher/mods/Bare");
    CHECK_INT(dxl_mod_check(dir, &m, &e), 0);
    CHECK(m.ini == NULL && m.user_ini == NULL);
    dxl_mod_free(&m);
    free(dir);

    /* Known by its link, named after it; its settings named after the
     * folder the link is to. */
    dir = at("home/data/dxlauncher/mods/Linked");
    CHECK_INT(dxl_mod_check(dir, &m, &e), 0);
    CHECK_STR(m.dir, dir);
    CHECK_STR(m.name, "Linked");
    CHECK(m.ini && strstr(m.ini, "/Linked/System/Target-1.0.ini"));
    dxl_mod_free(&m);
    free(dir);
    /* Its own settings, with its controls beside them, over another's. */
    dir = at("home/data/dxlauncher/mods/Picky");
    CHECK_INT(dxl_mod_check(dir, &m, &e), 0);
    CHECK(m.ini && strstr(m.ini, "/Picky/System/Main.ini"));
    CHECK(m.user_ini && strstr(m.user_ini, "/Picky/System/MainUser.ini"));
    dxl_mod_free(&m);
    free(dir);
    /* A relative folder, made absolute by the text. */
    char *cwd = getcwd(NULL, 0);
    if (cwd && chdir(root) == 0) {
        CHECK_INT(dxl_mod_check("game/./GameMod/", &m, &e), 0);
        char *want = at("game/GameMod");
        CHECK_STR(m.dir, want);
        free(want);
        dxl_mod_free(&m);
        CHECK_INT(chdir(cwd), 0);
    }
    free(cwd);

    const char *nots[] = { "game/MapPack", "game/Empty", "game/Copy", "game", "game/nothing-there" };
    for (size_t i = 0; i < sizeof nots / sizeof *nots; i++) {
        dir = at(nots[i]);
        CHECK_INT(dxl_mod_check(dir, &m, &e), -1);
        CHECK(dxl_err_msg(&e)[0] != '\0');
        free(dir);
    }
}

static void test_find(void) {
    dxl_mod_list l;
    dxl_mods_find(&l, game, mods);
    CHECK_INT(l.count, 7);
    if (l.count == 7) {
        CHECK_STR(l.items[0].name, "GameMod");
        CHECK_INT(l.items[0].where, DXL_MOD_GAME);
        CHECK_STR(l.items[1].name, "Bare");
        CHECK_INT(l.items[1].where, DXL_MOD_LAUNCHER);
        CHECK_STR(l.items[2].name, "Linked");
        CHECK_STR(l.items[3].name, "OutMod");
        CHECK_STR(l.items[4].name, "Picky");
        CHECK_STR(l.items[5].name, "Renamed");
        CHECK_STR(l.items[6].name, "RootSave");
    }
    /* One of a folder there already is not put in again. */
    dxl_mod m;
    char *dir = at("game/GameMod");
    dxl_mod_check(dir, &m, NULL);
    CHECK_INT(dxl_mod_list_add(&l, &m), -1);
    CHECK_INT(l.count, 7);
    dxl_mod_free(&m);
    free(dir);
    dxl_mod_list_free(&l);
    /* No mods folder yet. */
    dxl_mods_find(&l, game, "/nonexistent/mods");
    CHECK_INT(l.count, 1);
    dxl_mod_list_free(&l);
}

static void test_folders(void) {
    dxl_mod in, out;
    char *d = at("game/GameMod"), *o = at("home/data/dxlauncher/mods/OutMod");
    dxl_mod_check(d, &in, NULL);
    dxl_mod_check(o, &out, NULL);
    char *want = at("game/GameMod/System"), *got = dxl_mod_folder("..\\GameMod\\System\\*.u", system_dir, &in);
    CHECK_STR(got, want);
    free(got); free(want);
    /* In any case, as the engine finds a folder. */
    want = at("game/GameMod/Maps");
    got = dxl_mod_folder("..\\gamemod\\MAPS\\*.dx", system_dir, &in);
    CHECK_STR(got, want);
    free(got); free(want);
    want = at("game/GameMod/Save");
    got = dxl_mod_folder("..\\GameMod\\Save\\", system_dir, &in);
    CHECK_STR(got, want);
    free(got); free(want);
    CHECK(dxl_mod_folder("..\\System\\*.u", system_dir, &in) == NULL);
    CHECK(dxl_mod_folder("..\\HDTP\\System\\*.u", system_dir, &in) == NULL);
    /* Written for it in the game's folder, where it is not: its own, in
     * any case. */
    want = at("home/data/dxlauncher/mods/OutMod/system");
    got = dxl_mod_folder("..\\OutMod\\System\\*.u", system_dir, &out);
    CHECK_STR(got, want);
    free(got); free(want);
    want = at("home/data/dxlauncher/mods/OutMod/Textures");
    got = dxl_mod_folder("..\\outmod\\TEXTURES\\*.utx", system_dir, &out);
    CHECK_STR(got, want);
    free(got); free(want);
    /* Not its name, a folder of the game's, one it lacks, or out of the
     * game's folder. */
    CHECK(dxl_mod_folder("..\\OldName\\System\\*.u", system_dir, &out) == NULL);
    CHECK(dxl_mod_folder("..\\Maps\\*.dx", system_dir, &out) == NULL);
    CHECK(dxl_mod_folder("..\\OutMod\\Music\\*.umx", system_dir, &out) == NULL);
    CHECK(dxl_mod_folder("..\\..\\OutMod\\System\\*.u", system_dir, &out) == NULL);
    /* A link's mod: under the link, by its name or its folder's. */
    dxl_mod lk;
    char *l = at("home/data/dxlauncher/mods/Linked");
    dxl_mod_check(l, &lk, NULL);
    want = at("home/data/dxlauncher/mods/Linked/System");
    got = dxl_mod_folder("..\\Linked\\System\\*.u", system_dir, &lk);
    CHECK_STR(got, want);
    free(got); free(want);
    want = at("home/data/dxlauncher/mods/Linked/Save");
    got = dxl_mod_folder("..\\Target-1.0\\Save", system_dir, &lk);
    CHECK_STR(got, want);
    free(got); free(want);
    /* Named by the folder it is to, by its absolute path: still the link's. */
    char *t = at("elsewhere/Target-1.0/System/*.u");
    want = at("home/data/dxlauncher/mods/Linked/System");
    got = dxl_mod_folder(t, system_dir, &lk);
    CHECK_STR(got, want);
    free(got); free(want); free(t);
    dxl_mod_free(&lk);
    free(l);
    dxl_mod_free(&in);
    dxl_mod_free(&out);
    free(d); free(o);
}

static void test_paths(void) {
    dxl_mod m;
    char *d = at("game/GameMod");
    dxl_mod_check(d, &m, NULL);
    dxl_ini *sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    const char *v[16];
    size_t n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 6);
    char *a = at("game/GameMod/System/*.u"), *b = at("game/GameMod/Maps/*.dx");
    if (n == 6) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], "..\\GameMod\\Maps\\Mod_Intro.dx");   /* no pattern: as it is */
        CHECK_STR(v[3], "..\\System\\*.u");
        CHECK_STR(v[4], "..\\Maps\\*.dx");
        CHECK_STR(v[5], "..\\HDTP\\System\\*.u");
    }
    free(a); free(b);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);

    /* An ini for a folder of another name: the mod's folders, then its
     * paths as they are. */
    d = at("home/data/dxlauncher/mods/Renamed");
    dxl_mod_check(d, &m, NULL);
    sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 4);
    a = at("home/data/dxlauncher/mods/Renamed/System/*.u");
    b = at("home/data/dxlauncher/mods/Renamed/Maps/*.dx");
    if (n == 4) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], "..\\OldName\\System\\*.u");
        CHECK_STR(v[3], "..\\System\\*.u");
    }
    free(a); free(b);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);

    /* No ini: the game's paths after the mod's folders. */
    d = at("home/data/dxlauncher/mods/Bare");
    dxl_mod_check(d, &m, NULL);
    char *game_ini = at("game/System/DeusEx.ini");
    sys = dxl_ini_load(game_ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 5);
    a = at("home/data/dxlauncher/mods/Bare/System/*.u");
    b = at("home/data/dxlauncher/mods/Bare/Maps/*.dx");
    if (n == 5) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], "..\\System\\*.u");
        CHECK_STR(v[4], "..\\Textures\\*.utx");
    }
    free(a); free(b);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);
    free(game_ini);
}


/* The audit's paths: a profile's of the mod's, its other folders among them
 * (bugs.md LCORE.45) -- GameMod's own ini's, HDTP's beside it; Bare, with no
 * ini, the game's after its own; no ini with paths anywhere, none. */
static void test_audit_ini(void) {
    dxl_mod m;
    char *d = at("game/GameMod");
    dxl_mod_check(d, &m, NULL);
    dxl_ini *ini = dxl_mod_audit_ini(system_dir, &m);
    CHECK(ini != NULL);
    const char *v[16];
    size_t n = ini ? dxl_ini_get_all(ini, "Core.System", "Paths", v, 16) : 0;
    CHECK_INT(n, 6);
    char *a = at("game/GameMod/System/*.u");
    if (n == 6) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[5], "..\\HDTP\\System\\*.u");
    }
    free(a);
    dxl_ini_free(ini);
    dxl_mod_free(&m);
    free(d);

    d = at("home/data/dxlauncher/mods/Bare");
    dxl_mod_check(d, &m, NULL);
    ini = dxl_mod_audit_ini(system_dir, &m);
    n = ini ? dxl_ini_get_all(ini, "Core.System", "Paths", v, 16) : 0;
    CHECK_INT(n, 5);
    a = at("home/data/dxlauncher/mods/Bare/System/*.u");
    if (n == 5) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[2], "..\\System\\*.u");
    }
    free(a);
    dxl_ini_free(ini);
    char *none = at("nowhere/System");
    CHECK(dxl_mod_audit_ini(none, &m) == NULL);
    free(none);
    dxl_mod_free(&m);
    free(d);
}

/* The first Paths= line, the mod's: dxl_ini_get gives the last, the value
 * the engine reads for a key given once. */
static const char *first_path(const dxl_ini *sys) {
    const char *v[1];
    return sys && dxl_ini_get_all(sys, "Core.System", "Paths", v, 1) ? v[0] : NULL;
}

/* Back to the defaults on a mod's profile: the mod's own settings and
 * controls, as its import takes them; the game's where it has none. */
static void test_defaults(void) {
    dxl_mod m;
    dxl_ini *sys = NULL, *usr = NULL;
    char *d = at("game/GameMod");
    dxl_mod_check(d, &m, NULL);
    dxl_profile_defaults(system_dir, &m, &sys, &usr);
    CHECK(sys && !strcmp(dxl_ini_get(sys, "URL", "Class"), "GameMod.ModPlayer"));
    CHECK(sys && !strcmp(dxl_ini_get(sys, "DeusEx.MenuScreenJoinGame", "MasterServerAddress"),
                         "master.333networks.com"));
    CHECK(usr && !strcmp(dxl_ini_get(usr, "Engine.Input", "F1"), "TheMods"));
    dxl_ini_free(sys);
    dxl_ini_free(usr);
    dxl_mod_free(&m);
    free(d);

    /* OutMod: its Default.ini and DefUser.ini are its own. */
    d = at("home/data/dxlauncher/mods/OutMod");
    dxl_mod_check(d, &m, NULL);
    dxl_profile_defaults(system_dir, &m, &sys, &usr);
    CHECK(first_path(sys) && strstr(first_path(sys), "OutMod") != NULL);
    CHECK(usr && !strcmp(dxl_ini_get(usr, "Engine.Input", "F1"), "Out"));
    dxl_ini_free(sys);
    dxl_ini_free(usr);
    dxl_mod_free(&m);
    free(d);

    /* Bare, with none, and the game: DefUser.ini's controls; no Default.ini
     * in this install. */
    d = at("home/data/dxlauncher/mods/Bare");
    dxl_mod_check(d, &m, NULL);
    for (int i = 0; i < 2; i++) {
        dxl_profile_defaults(system_dir, i ? NULL : &m, &sys, &usr);
        CHECK(sys == NULL);
        CHECK(usr && !strcmp(dxl_ini_get(usr, "Engine.Input", "F1"), "TheGames"));
        dxl_ini_free(sys);
        dxl_ini_free(usr);
    }
    dxl_mod_free(&m);
    free(d);
}

static void test_import(void) {
    char *home = at("home");
    dxl_env_set("DXL_HOME", home);
    dxl_xdg x;
    dxl_xdg_open(&x, NULL);
    dxl_profile p;
    CHECK_INT(dxl_profile_open(&p, &x, "gamemod", NULL), 0);
    dxl_mod m;
    char *d = at("game/GameMod");
    dxl_mod_check(d, &m, NULL);
    CHECK_INT(scratch_writable(game, 0), 0);

    dxl_import r;
    dxl_err e;
    CHECK_INT(dxl_profile_import_mod(&p, system_dir, &m, 1, &r, &e), 0);
    CHECK(strstr(r.system_from, "/GameMod/System/GameMod.ini") != NULL);
    CHECK(strstr(r.user_from, "/GameMod/System/GameModUser.ini") != NULL);
    CHECK(strstr(r.saves_from, "/GameMod/Save") != NULL);
    CHECK_INT(r.saves, 1);   /* Save0002; never Current */
    CHECK_INT(r.shots, 0);
    CHECK_INT(r.master_replaced, 1);
    CHECK_INT(dxl_path_exists(p.dir), 0);

    CHECK_INT(dxl_profile_import_mod(&p, system_dir, &m, 0, &r, &e), 0);
    CHECK_INT(scratch_writable(game, 1), 0);

    dxl_ini *sys = dxl_ini_load(p.system_ini, NULL);
    CHECK(sys != NULL);
    if (sys) {
        CHECK_STR(dxl_ini_get(sys, "URL", "Class"), "GameMod.ModPlayer");
        CHECK_STR(dxl_ini_get(sys, "Core.System", "SavePath"), p.save_dir);
        CHECK_STR(dxl_ini_get(sys, "Core.System", "CachePath"), p.cache_dir);
        char *first = at("game/GameMod/System/*.u");
        CHECK_STR(first_path(sys), first);
        free(first);
        CHECK_STR(dxl_ini_get(sys, "DeusEx.MenuScreenJoinGame", "MasterServerAddress"), "master.333networks.com");
        dxl_ini_free(sys);
    }
    dxl_ini *usr = dxl_ini_load(p.user_ini, NULL);
    CHECK(usr && dxl_ini_get(usr, "Engine.Input", "F1") && !strcmp(dxl_ini_get(usr, "Engine.Input", "F1"), "TheMods"));
    dxl_ini_free(usr);
    char *save = dxl_path_join(p.save_dir, "Save0002/SaveInfo.dxs"), *theirs = dxl_path_join(p.save_dir, "Save0001");
    CHECK_INT(dxl_path_exists(save), 1);
    CHECK_INT(dxl_path_exists(theirs), 0);
    free(save); free(theirs);
    dxl_mod_free(&m);
    dxl_profile_free(&p);
    free(d);

    /* A link's mod: its saves, its paths under the link. */
    CHECK_INT(dxl_profile_open(&p, &x, "linked", NULL), 0);
    d = at("home/data/dxlauncher/mods/Linked");
    dxl_mod_check(d, &m, NULL);
    CHECK_INT(dxl_profile_import_mod(&p, system_dir, &m, 0, &r, &e), 0);
    CHECK_INT(r.saves, 1);
    sys = dxl_ini_load(p.system_ini, NULL);
    char *own = at("home/data/dxlauncher/mods/Linked/System/*.u");
    CHECK(first_path(sys) && !strcmp(first_path(sys), own));
    free(own);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    dxl_profile_free(&p);
    free(d);

    /* SavePath the mod's own folder: none of its folders taken for saves. */
    CHECK_INT(dxl_profile_open(&p, &x, "rootsave", NULL), 0);
    d = at("home/data/dxlauncher/mods/RootSave");
    dxl_mod_check(d, &m, NULL);
    CHECK_INT(dxl_profile_import_mod(&p, system_dir, &m, 1, &r, &e), 0);
    CHECK_INT(r.saves, 0);
    dxl_mod_free(&m);
    dxl_profile_free(&p);
    free(d);

    /* A mod with no ini: the game's settings and controls, no saves. */
    CHECK_INT(dxl_profile_open(&p, &x, "bare", NULL), 0);
    d = at("home/data/dxlauncher/mods/Bare");
    dxl_mod_check(d, &m, NULL);
    CHECK_INT(dxl_profile_import_mod(&p, system_dir, &m, 0, &r, &e), 0);
    CHECK(strstr(r.system_from, "/game/System/DeusEx.ini") != NULL);
    CHECK(strstr(r.user_from, "/game/System/DefUser.ini") != NULL);
    CHECK_INT(r.saves, 0);
    sys = dxl_ini_load(p.system_ini, NULL);
    char *first = at("home/data/dxlauncher/mods/Bare/System/*.u");
    CHECK(first_path(sys) && !strcmp(first_path(sys), first));
    CHECK(sys && !strcmp(dxl_ini_get(sys, "URL", "Class"), "DeusEx.JCDentonMale"));
    free(first);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    dxl_profile_free(&p);
    free(d);
    dxl_xdg_free(&x);
    dxl_env_set("DXL_HOME", NULL);
    free(home);
}

/* Laid out as over the game: each folder its ini names, the mod's own copy
 * first, by its absolute path, the game's after it where the game has one. */
static void test_overlay(void) {
    dxl_mod m;
    char *d = at("more/Overlay");
    CHECK_INT(dxl_mod_check(d, &m, NULL), 0);
    CHECK(m.own_system == 0);
    dxl_ini *sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    const char *v[16];
    size_t n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 6);
    char *a = at("more/Overlay/System/*.u"), *b = at("more/Overlay/OverMaps/*.dx"), *c = at("more/Overlay/Textures/*.utx");
    if (n == 6) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], c);
        CHECK_STR(v[3], "..\\System\\*.u");
        CHECK_STR(v[4], "..\\Maps\\*.dx");
        CHECK_STR(v[5], "..\\Textures\\*.utx");
    }
    free(a); free(b); free(c);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);

    /* Its ini in a folder's System, named after the mod, its controls beside
     * it; its paths its own folders, the game's System after them. */
    d = at("more/Nested");
    CHECK_INT(dxl_mod_check(d, &m, NULL), 0);
    char *want = at("more/Nested/NestedV9/System/nested.ini");
    CHECK_STR(m.ini, want);
    free(want);
    want = at("more/Nested/NestedV9/System/nestedUser.ini");
    CHECK_STR(m.user_ini, want);
    free(want);
    sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 3);
    a = at("more/Nested/NestedV9/System/*.u");
    b = at("more/Nested/System/*.u");
    if (n == 3) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], "..\\System\\*.u");
    }
    free(a); free(b);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);
}

/* Running from a System of its own: its paths as that System makes them,
 * one out of its folder the game's where it is not there; its launcher's
 * <name>DefUser.ini its controls; its saves by its SavePath from there. */
static void test_own_system(void) {
    dxl_mod m;
    char *d = at("game/Mods/OwnSys");
    CHECK_INT(dxl_mod_check(d, &m, NULL), 0);
    CHECK(m.own_system == 1);
    char *want = at("game/Mods/OwnSys/System/OwnSysDefault.ini");
    CHECK_STR(m.ini, want);
    free(want);
    want = at("game/Mods/OwnSys/System/OwnSysDefUser.ini");
    CHECK_STR(m.user_ini, want);
    free(want);
    want = at("game/Mods/OwnSys/System");
    char *own = dxl_mod_own_system(d);
    CHECK_STR(own, want);
    free(own);
    free(want);
    dxl_ini *sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    const char *v[16];
    size_t n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 4);
    char *a = at("game/Mods/OwnSys/System/*.u"), *b = at("game/Mods/OwnSys/Maps/*.dx"), *c = at("game/System/*.u");
    if (n == 4) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], c);
        CHECK_STR(v[3], "..\\..\\Shared\\System\\*.u");
    }
    free(a); free(b); free(c);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);

    /* Anywhere else: ..\..\..\System climbs out of it to no folder, the
     * game's System taken. Core.dll in any case. */
    d = at("more/FarSys");
    CHECK_INT(dxl_mod_check(d, &m, NULL), 0);
    CHECK(m.own_system == 1);
    sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 2);
    a = at("more/FarSys/System/*.u");
    b = at("game/System/*.u");
    if (n == 2) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
    }
    free(a); free(b);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(d);

    /* A mod that does not: no System of its own to run from. */
    d = at("game/GameMod");
    CHECK(dxl_mod_own_system(d) == NULL);
    free(d);
}

/* A mod's profile's paths for its mod moved (bugs.md LUI.10): those under
 * the folder it had made the mod's where it is now, in their places, the
 * others as they are; again, nothing changes. For the game's folder moved
 * with the mod in it, the game's own paths under it moved too. */
static void test_move(void) {
    dxl_mod m;
    char *d = at("game/GameMod");
    dxl_mod_check(d, &m, NULL);
    dxl_ini *sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    dxl_mod_free(&m);
    /* The profile's paths as made, the mod at another place now. */
    scratch_write(root, "moved/Game Mod/System/GameMod.u", "pkg");
    scratch_write(root, "moved/Game Mod/Maps/Mod_Intro.dx", "map");
    char *to = at("moved/Game Mod");
    CHECK_INT(dxl_mod_check(to, &m, NULL), 0);
    for (int again = 0; again < 2; again++) {
        dxl_mod_move_paths(sys, d, to, system_dir, &m);
        const char *v[16];
        size_t n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
        CHECK_INT(n, 6);
        char *a = at("moved/Game Mod/System/*.u"), *b = at("moved/Game Mod/Maps/*.dx");
        if (n == 6) {
            CHECK_STR(v[0], a);
            CHECK_STR(v[1], b);
            CHECK_STR(v[2], "..\\GameMod\\Maps\\Mod_Intro.dx");
            CHECK_STR(v[3], "..\\System\\*.u");
            CHECK_STR(v[5], "..\\HDTP\\System\\*.u");
        }
        free(a); free(b);
    }
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(to);
    free(d);

    /* Its own System's, as made with the game's System by its absolute
     * path: the game's folder moved, the mod in it. */
    d = at("game/Mods/OwnSys");
    dxl_mod_check(d, &m, NULL);
    sys = dxl_ini_load(m.ini, NULL);
    dxl_mod_set_paths(sys, system_dir, &m);
    dxl_mod_free(&m);
    scratch_write(root, "game2/System/Core.u", "pkg");
    scratch_write(root, "game2/Mods/OwnSys/System/Core.dll", "dll");
    scratch_write(root, "game2/Mods/OwnSys/System/OwnSys.u", "pkg");
    scratch_write(root, "game2/Mods/OwnSys/Maps/OS.dx", "map");
    char *game2 = at("game2"), *sys2 = at("game2/System");
    to = at("game2/Mods/OwnSys");
    CHECK_INT(dxl_mod_check(to, &m, NULL), 0);
    dxl_mod_move_paths(sys, game, game2, sys2, &m);
    const char *v[16];
    size_t n = dxl_ini_get_all(sys, "Core.System", "Paths", v, 16);
    CHECK_INT(n, 4);
    char *a = at("game2/Mods/OwnSys/System/*.u"), *b = at("game2/Mods/OwnSys/Maps/*.dx"), *c = at("game2/System/*.u");
    if (n == 4) {
        CHECK_STR(v[0], a);
        CHECK_STR(v[1], b);
        CHECK_STR(v[2], c);
        CHECK_STR(v[3], "..\\..\\Shared\\System\\*.u");
    }
    free(a); free(b); free(c);
    dxl_ini_free(sys);
    dxl_mod_free(&m);
    free(to); free(game2); free(sys2);
    free(d);

    /* By the folder's text, whole names only. */
    char *r = dxl_mod_rebased("/a/Deus Ex/Mod/System/*.u", "/a/Deus Ex", "/b/DX");
    CHECK_STR(r, "/b/DX/Mod/System/*.u");
    free(r);
    CHECK(dxl_mod_rebased("/a/Deus Ex2/Mod", "/a/Deus Ex", "/b/DX") == NULL);
    CHECK(dxl_mod_rebased("..\\System\\*.u", "/a/Deus Ex", "/b/DX") == NULL);
}

/* The engine's audit of a mod's natives read (bugs.md LCORE.27): whole,
 * with the first few lacking named; a mod lacking none; an answer cut
 * short, or of another form, none. */
static void test_natives(void) {
    dxl_mod_natives n;
    char text[600];
    const char *lacking =
        "native-audit: /m/System\r\ndamaged: Bad.u: cut short\r\nlacks: Rev.A.One\r\nlacks: Rev.A.Two (4090)\r\n"
        "lacks: Rev.B.Three\r\nlacks: Rev.C.Four\r\nnatives: 9 declared, 5 the engine has, 4 it lacks\r\n";
    CHECK_INT(dxl_mod_natives_parse(lacking, &n), 0);
    CHECK_INT(n.known, 1);
    CHECK_INT(n.declared, 9);
    CHECK_INT(n.lacking, 4);
    CHECK_INT(n.named, 3);
    CHECK_STR(n.first[1], "Rev.A.Two (4090)");
    CHECK_INT(dxl_mod_natives_lack(&n), 1);
    dxl_mod_natives_text(&n, text, sizeof text);
    CHECK_STR(text, "does not play: native code of its own, 4 functions DXEngine lacks (Rev.A.One, Rev.A.Two "
                    "(4090), Rev.B.Three, ...)");

    CHECK_INT(dxl_mod_natives_parse("native-audit: /m\nlacks: X.Y.Z\nnatives: 1 declared, 0 the engine has, 1 it "
                                    "lacks\n", &n), 0);
    dxl_mod_natives_text(&n, text, sizeof text);
    CHECK_STR(text, "does not play: native code of its own, 1 function DXEngine lacks (X.Y.Z)");

    CHECK_INT(dxl_mod_natives_parse("native-audit: /m\nnatives: 3 declared, 3 the engine has, 0 it lacks\n", &n), 0);
    CHECK_INT(dxl_mod_natives_lack(&n), 0);
    dxl_mod_natives_text(&n, text, sizeof text);
    CHECK_STR(text, "");

    CHECK_INT(dxl_mod_natives_parse("native-audit: /m\nlacks: X.Y.Z\n", &n), -1);
    CHECK_INT(n.known, 0);
    CHECK_INT(dxl_mod_natives_lack(&n), 0);
    CHECK_INT(dxl_mod_natives_parse("natives: 1 declared, 0 the engine has, 1 it lacks\n", &n), -1);
    CHECK_INT(dxl_mod_natives_parse("natives: many\n", &n), -1);
    CHECK_INT(dxl_mod_natives_parse("", &n), -1);
}

TEST_MAIN_BEGIN
    make_all();
    RUN(test_check);
    RUN(test_find);
    RUN(test_folders);
    RUN(test_paths);
    RUN(test_audit_ini);
    RUN(test_import);
    RUN(test_defaults);
    RUN(test_overlay);
    RUN(test_own_system);
    RUN(test_move);
    RUN(test_natives);
    scratch_remove(root);
    free(root);
TEST_MAIN_END
