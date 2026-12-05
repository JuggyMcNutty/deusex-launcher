/* Mods. A mod is a folder of its own, in the game's folder or anywhere,
 * with a System folder (any case) of its packages, and is played through a
 * profile of its own (core/profile.h's dxl_profile_import_mod) whose paths
 * name the mod's folders before the game's, by their absolute paths: the
 * engine finds its packages and maps there, and, with its int-paths
 * feature, its .int files' text (DXEngine's NATIVES.md, mods). Nothing
 * of it is copied but its saves, and nothing is written to it. A mod is
 * known by the folder it is found by, a link's kept, and its name is that
 * folder's.
 *
 * Its settings are its own ini's when it has one: one of System's with
 * [Core.System] Paths, the one named after the mod's folder (or the folder
 * a link of it is to) first, then one with its own <name>User.ini beside
 * it, then any but Default.ini, then Default.ini. Its controls are the
 * user ini beside that one: <name>User.ini, User.ini beside DeusEx.ini,
 * else DefUser.ini.
 */
#ifndef DXL_MODS_H
#define DXL_MODS_H

#include "core/common.h"
#include "core/ini.h"

typedef enum {
    DXL_MOD_GAME,        /* a folder of the game's folder */
    DXL_MOD_LAUNCHER,    /* a folder of the launcher's mods folder */
    DXL_MOD_ELSEWHERE    /* anywhere else: one shown, or a profile's */
} dxl_mod_where;

typedef struct {
    char *dir;           /* its folder, absolute, as it is found: a link's kept */
    char *name;          /* the folder's name */
    char *system_dir;    /* its System folder */
    char *ini;           /* its own settings; NULL for none */
    char *user_ini;      /* its own controls; NULL for none */
    int   packages;      /* System's packages (.u) */
    int   own_system;    /* it runs from its System, its own Core.dll there (Transcended's,
                          * Revision's): its ini's paths are taken from there, and the
                          * engine is given --system */
    dxl_mod_where where;
} dxl_mod;

/* dir as a mod: 0 and m filled, else -1 and why: no System folder, no
 * packages in it, or a copy of the game (System's DeusEx.exe). */
int  dxl_mod_check(const char *dir, dxl_mod *m, dxl_err *err);
/* A folder the player points at, as a mod: dir, or the folder above when
 * dir is the mod's own System folder, as the game's folder is taken by its
 * System. 0 and m filled, else -1 and why dir itself is none. */
int  dxl_mod_chosen(const char *dir, dxl_mod *m, dxl_err *err);
void dxl_mod_free(dxl_mod *m);
/* A mod folder's own System, which it runs from: its System folder when
 * that holds its own Core.dll, else NULL. Caller frees. */
char *dxl_mod_own_system(const char *dir);
/* to a copy of from, its own strings. */
void dxl_mod_copy(dxl_mod *to, const dxl_mod *from);
/* What a mod's where says: "in the game's folder", "in the launcher's mods
 * folder", "elsewhere". */
const char *dxl_mod_where_text(dxl_mod_where where);

#define DXL_MODS_MAX 64

typedef struct {
    dxl_mod items[DXL_MODS_MAX];
    int     count;
} dxl_mod_list;

/* The mods in the game's folder (each of game_root's folders that is one)
 * then in the launcher's mods folder (mods_dir's), each in name order, at
 * most DXL_MODS_MAX; either may be NULL. */
void dxl_mods_find(dxl_mod_list *l, const char *game_root, const char *mods_dir);
/* A copy of m put in l, unless one of its folder is there already or l is
 * full: 0 when it is put in. */
int  dxl_mod_list_add(dxl_mod_list *l, const dxl_mod *m);
void dxl_mod_list_free(dxl_mod_list *l);

/* The folder of the mod's a folder named in one of its ini's paths comes
 * to, under the mod's dir (value with backslashes or not, a pattern as its
 * last part left off): a folder of the mod's as the engine resolves it, a
 * relative one against the game's System folder in any case; or
 * ..\<the mod's name>\<rest>, the mod's ini's path for it in the game's
 * folder, where it is not -- its name, or that of the folder a link of it
 * is to: the mod's <rest>, when it has it. NULL when it is not the mod's.
 * Caller frees. */
char *dxl_mod_folder(const char *value, const char *game_system_dir, const dxl_mod *m);

/* A mod's profile's paths, made in sys, the ini the profile is made from
 * (the mod's own, or the game's): the mod's folders first, by their
 * absolute paths -- each path to a folder of the mod's (dxl_mod_folder),
 * or with none (no ini, or one written for a folder of another name) the
 * mod's System, Maps, Textures, Sounds and Music --, then the other paths
 * as they are, which the engine resolves against the game's System
 * folder; each once. A path whose last part is no pattern (* or ?) is
 * kept as it is. */
void dxl_mod_set_paths(dxl_ini *sys, const char *game_system_dir, const dxl_mod *m);

/* The paths a profile of the mod m would play with, for the engine's audit
 * of its natives: the ini a profile is made from -- the mod's own, else the
 * game's DeusEx.ini, else its Default.ini -- with the mod's paths made in it
 * (dxl_mod_set_paths); NULL where there is
 * no ini to make them from. A mod of several folders (GMDX's HDTP) has its
 * packages' imports found there, as its game would. Caller frees. */
dxl_ini *dxl_mod_audit_ini(const char *game_system_dir, const dxl_mod *m);

/* path with from, the whole of it or a folder it begins with, by its text,
 * made to; NULL where it does not begin so. Caller frees. */
char *dxl_mod_rebased(const char *path, const char *from, const char *to);
/* A mod's profile's paths in sys, its DeusEx.ini as dxl_mod_set_paths made
 * them, made for the mod m at a folder of another place: each path under
 * from -- the folder the mod was at, or the game's folder it was in, by the
 * profile's own text -- given to in its place, in its place among the
 * others, then the mod's paths made again (dxl_mod_set_paths), which a
 * mod's folder of the same layout leaves as they are. */
void dxl_mod_move_paths(dxl_ini *sys, const char *from, const char *to, const char *game_system_dir,
                        const dxl_mod *m);

/* What the engine's audit of a mod's natives answered (DXEngine's
 * --audit-natives, its feature audit-natives: the natives its System's
 * packages declare that the engine has none for). A mod that declares one
 * has native code of its own, and does not play: a call of it stops the
 * game (DXEngine's NATIVES.md, mods; bugs.md LCORE.27). */
#define DXL_MOD_NATIVES_NAMED 3
typedef struct {
    int  known;                  /* the answer was whole: its last line there */
    int  declared, lacking;
    int  named;                  /* those of lacking in first */
    char first[DXL_MOD_NATIVES_NAMED][128];   /* Package.Class.Function, the first few */
} dxl_mod_natives;

/* The audit's output, text, read into n: 0 when it is whole, else -1 and
 * n unknown (known 0). */
int  dxl_mod_natives_parse(const char *text, dxl_mod_natives *n);
/* What is said of a mod the audit found lacking: "does not play: native
 * code of its own, ..." with how many and the first named; "" for one
 * known to lack none, or not known. */
void dxl_mod_natives_text(const dxl_mod_natives *n, char *out, size_t size);
/* Whether the audit found it lacking: it does not play. */
int  dxl_mod_natives_lack(const dxl_mod_natives *n);

#endif
