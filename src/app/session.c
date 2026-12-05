#define _GNU_SOURCE
#include "app/session.h"
#include "platform/fs.h"
#include "core/config.h"
#include "core/engine_settings.h"
#include "core/log.h"
#include "core/paths.h"
#include "platform/process.h"
#include "platform/trash.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LAUNCHER "Launcher"
#define ENGINE_NAME "DXEngine" DXL_EXE_SUFFIX

int dxl_session_open(dxl_session *s, const char *profile_id, dxl_err *err) {
    memset(s, 0, sizeof *s);
    if (dxl_xdg_open(&s->xdg, err) != 0) return -1;

    char *self = dxl_path_self();
    s->app_dir = self ? dxl_path_dirname(self) : dxl_xstrdup(".");
    free(self);
    s->data_dir = dxl_path_join(s->app_dir, "data");

    s->ini_path = dxl_path_join(s->xdg.config, "launcher.ini");
    s->ini = dxl_ini_load_utf8(s->ini_path, NULL);
    if (!s->ini) {
        s->ini = dxl_ini_new_utf8();
        dxl_ini_set_eol(s->ini, "\n");
    }
    /* DXL_ENGINE's, launcher.ini's, or the launcher's own. */
    const char *engine = getenv("DXL_ENGINE"), *chosen = dxl_ini_get(s->ini, LAUNCHER, "Engine");
    s->engine_by_env = engine && *engine;
    if (s->engine_by_env) s->engine = dxl_fs_path(engine);
    else if (chosen && *chosen) s->engine = dxl_xstrdup(chosen);
    else s->engine = dxl_session_own_engine(s);
    /* Absolute, from where the launcher started: the game runs in the
     * install's System folder, where a relative one is another file or
     * none. */
    if (!dxl_fs_is_absolute(s->engine)) {
        char *cwd = dxl_fs_cwd();
        if (cwd) {
            char *abs = dxl_path_join(cwd, s->engine);
            free(s->engine);
            s->engine = abs;
            free(cwd);
        }
    }

    const char *id = profile_id;
    if (!id || !*id) id = dxl_ini_get(s->ini, LAUNCHER, "Profile");
    if (!id || !*id) id = DXL_PROFILE_DEFAULT;
    if (dxl_profile_open(&s->profile, &s->xdg, id, err) != 0) return -1;
    dxl_ini_set(s->ini, LAUNCHER, "Profile", s->profile.id);
    return 0;
}

void dxl_session_close(dxl_session *s) {
    if (!s) return;
    dxl_install_free(&s->install);
    dxl_profile_free(&s->profile);
    dxl_ini_free(s->ini);
    dxl_xdg_free(&s->xdg);
    free(s->app_dir); free(s->data_dir); free(s->engine); free(s->ini_path);
    memset(s, 0, sizeof *s);
}

int dxl_session_save(dxl_session *s, dxl_err *err) {
    /* launcher.ini and the profile's file, each whatever the other's did;
     * the first failure is the one told. */
    int rc = 0;
    dxl_err second;
    if (dxl_ini_dirty(s->ini) || !dxl_path_exists(s->ini_path)) {
        if (dxl_path_mkdirs(s->xdg.config) != 0) {
            dxl_err_set(err, "cannot create %s", s->xdg.config);
            rc = -1;
        } else if (dxl_ini_save(s->ini, s->ini_path, err) != 0) {
            rc = -1;
        }
    }
    if (dxl_profile_exists(&s->profile) && dxl_ini_dirty(s->profile.ini) &&
        dxl_profile_save(&s->profile, rc == 0 ? err : &second) != 0)
        rc = -1;
    return rc;
}

static void install_section(const char *id, char *out, size_t size) {
    snprintf(out, size, "Install.%s", id);
}

const char *dxl_session_install_path(const dxl_session *s, const char *id) {
    if (!id || !*id) return NULL;
    char section[128];
    install_section(id, section, sizeof section);
    return dxl_ini_get(s->ini, section, "Path");
}

size_t dxl_session_installs(const dxl_session *s, const char **paths, size_t max) {
    const char *sections[64];
    size_t n = dxl_ini_sections(s->ini, "Install.", sections, 64), k = 0;
    for (size_t i = 0; i < n && i < 64; i++) {
        const char *path = dxl_ini_get(s->ini, sections[i], "Path");
        if (!path || !*path) continue;
        if (paths && k < max) paths[k] = path;
        k++;
    }
    return k;
}

void dxl_session_remember_install(dxl_session *s, const dxl_install *in, char *id, size_t size) {
    char mine[96];
    dxl_install_id(in, mine, sizeof mine);
    char section[128];
    install_section(mine, section, sizeof section);
    dxl_ini_set(s->ini, section, "Path", in->root);
    dxl_ini_set(s->ini, section, "Version", in->build ? in->build->version : "unknown");
    dxl_ini_set(s->ini, section, "SHA1", in->sha1);
    if (id) snprintf(id, size, "%s", mine);
}

int dxl_session_check_install(dxl_session *s) {
    dxl_install_free(&s->install);
    const char *path = dxl_session_install_path(s, dxl_profile_get(&s->profile, "Install"));
    if (!path) return -1;
    return dxl_install_check(path, &s->install);
}

int dxl_session_make_profile(dxl_session *s, const dxl_install *in, const dxl_mod *mod, const char *name,
                             dxl_import *report, dxl_err *err) {
    dxl_made made;
    if (dxl_profile_import_watched(&s->profile, in->system_dir, mod, NULL, NULL, &made, report, err) != 0)
        return -1;
    return dxl_session_made_profile(s, in, mod, name, &made, report, err);
}

int dxl_session_made_profile(dxl_session *s, const dxl_install *in, const dxl_mod *mod, const char *name,
                             dxl_made *made, const dxl_import *report, dxl_err *err) {
    char id[96];
    dxl_session_remember_install(s, in, id, sizeof id);
    dxl_profile_set(&s->profile, "Name", name && *name ? name : mod ? mod->name : "Deus Ex");
    dxl_profile_set(&s->profile, "Install", id);
    if (mod) dxl_profile_set(&s->profile, "Mod", mod->dir);
    /* No profile.ini, no profile: what the import made goes with it. */
    if (dxl_profile_save(&s->profile, err) != 0) {
        dxl_profile_unmake(made);
        return -1;
    }
    dxl_made_free(made);
    dxl_ini_set(s->ini, LAUNCHER, "Profile", s->profile.id);
    /* launcher.ini with it at once, the install the profile names in it,
     * whatever stops the run after (an engine refused). */
    if (dxl_session_save(s, err) != 0) return -1;
    dxl_log("profile %s made from %s%s%s (DeusEx.ini from %s, User.ini from %s, %d saves, %d shots)",
            s->profile.id, in->root, mod ? " and the mod " : "", mod ? mod->dir : "", report->system_from,
            report->user_from, report->saves, report->shots);
    dxl_session_check_install(s);   /* what the screens say of it; the profile is made either way */
    return 0;
}

int dxl_session_begin_with(dxl_session *s, const dxl_preset *graphics, const dxl_pad_preset *layout,
                           dxl_err *err) {
    if (!graphics && !layout) return 0;
    dxl_config *c = dxl_config_open_files(s->install.system_dir ? s->install.system_dir : ".", DXL_GAME_PACKAGE,
                                          s->profile.system_ini, s->profile.user_ini);
    char *json = dxl_path_join(s->profile.engine_dir, "Settings.json");
    char *def = dxl_path_join(s->data_dir, "engine-settings.json.default");
    dxl_stores st;
    memset(&st, 0, sizeof st);
    st.system = dxl_config_ini(c);
    st.user = dxl_config_user_ini(c);
    st.launcher = s->ini;
    st.profile = s->profile.ini;
    st.engine = dxl_es_open(json, def);
    if (graphics) dxl_preset_apply(&st, graphics);
    if (layout && st.user) dxl_bindings_apply(st.user, layout);
    int rc = dxl_config_save(c, err);
    if (rc == 0 && st.engine && dxl_es_dirty(st.engine)) rc = dxl_es_save(st.engine, err);
    dxl_es_free(st.engine);
    dxl_config_free(c);
    free(json);
    free(def);
    if (rc == 0)
        dxl_log("profile %s begun with %s graphics and %s", s->profile.id, graphics ? graphics->label : "the engine's",
                layout ? layout->label : "the controls as imported");
    return rc;
}

int dxl_session_use_profile(dxl_session *s, const char *id, dxl_err *err) {
    dxl_profile next;
    if (dxl_profile_open(&next, &s->xdg, id, err) != 0) return -1;
    /* launcher.ini names a made one first: when it cannot, nothing changes. */
    if (dxl_profile_exists(&next)) {
        char was[DXL_PROFILE_ID_MAX + 1];
        const char *old = dxl_ini_get(s->ini, LAUNCHER, "Profile");
        snprintf(was, sizeof was, "%s", old ? old : "");
        dxl_ini_set(s->ini, LAUNCHER, "Profile", next.id);
        if (dxl_session_save(s, err) != 0) {
            if (was[0]) dxl_ini_set(s->ini, LAUNCHER, "Profile", was);
            dxl_profile_free(&next);
            return -1;
        }
    }
    dxl_profile_free(&s->profile);
    s->profile = next;
    dxl_session_check_install(s);
    dxl_log("profile %s: in use%s", s->profile.id, dxl_profile_exists(&s->profile) ? "" : ", to be made");
    return 0;
}

int dxl_session_copy_profile(dxl_session *s, const char *from, const char *name, char *id, size_t size,
                             dxl_err *err) {
    dxl_profile src, to;
    if (dxl_profile_open(&src, &s->xdg, from, err) != 0) return -1;
    if (dxl_profile_new_id(&s->xdg, name, id, size) != 0) {
        dxl_err_set(err, "no id left for a profile named %s", name);
        dxl_profile_free(&src);
        return -1;
    }
    if (dxl_profile_open(&to, &s->xdg, id, err) != 0) {
        dxl_profile_free(&src);
        return -1;
    }
    int rc = dxl_profile_copy(&src, &to, err);
    dxl_profile_free(&to);
    dxl_profile_free(&src);
    if (rc == 0) rc = dxl_session_rename_profile(s, id, name, err);
    if (rc == 0) dxl_log("profile %s: a copy of %s's settings", id, from);
    return rc;
}

int dxl_session_rename_profile(dxl_session *s, const char *id, const char *name, dxl_err *err) {
    if (!strcmp(id, s->profile.id)) {
        dxl_profile_set(&s->profile, "Name", name);
        return dxl_profile_save(&s->profile, err);
    }
    dxl_profile p;
    if (dxl_profile_open(&p, &s->xdg, id, err) != 0) return -1;
    dxl_profile_set(&p, "Name", name);
    int rc = dxl_profile_save(&p, err);
    dxl_profile_free(&p);
    return rc;
}

int dxl_session_delete_profile(dxl_session *s, const char *id, int for_good, char *why, size_t why_size,
                               dxl_err *err) {
    if (!strcmp(id, s->profile.id)) {
        dxl_err_set(err, "%s is the profile in use", id);
        return -1;
    }
    dxl_profile p;
    if (dxl_profile_open(&p, &s->xdg, id, err) != 0) return -1;
    char *dirs[4];
    dxl_profile_folders(&p, dirs);
    dxl_profile_free(&p);
    /* The settings, data and state folders, all of them or none. The cache
     * folder, the net's downloads alone, made again at need, is deleted
     * outright after them: it is often on a file system of its own (a
     * tmpfs, a subvolume) whose top is not the user's (bugs.md LAPP.26). */
#ifdef _WIN32
    /* Windows' Recycle Bin takes a folder of any drive: all four go there. */
    (void)for_good;
    if (why && why_size) why[0] = '\0';
    int rc = dxl_trash_all(dirs, 4, s->xdg.data_home, err);
    if (rc == 0) dxl_log("profile %s: to the trash", id);
#else
    /* Each to its own file system's trash; one that no trash takes, for
     * good on the player's yes alone. */
    int rc = dxl_trash_or_delete(dirs, 3, s->xdg.data_home, for_good, why, why_size, err);
    if (rc == DXL_TRASH_NONE) dxl_log("profile %s: a folder no trash takes: %s", id, dxl_err_msg(err));
    if (rc == 0 || rc == 1) {
        dxl_log("profile %s: %s", id, for_good ? "to the trash, what no trash takes deleted for good" : "to the trash");
        if (dxl_fs_remove_tree(dirs[3]) != 0) {
            /* The profile is gone; what is left of its cache is said, for
             * the player to remove: nothing lists it, and it keeps its id. */
            dxl_log("warning: %s is left: %s", dirs[3], strerror(errno));
            if (rc == 0) dxl_err_set(err, "its cache folder could not be removed: %s", dirs[3]);
            rc = 1;
        }
    }
#endif
    for (int i = 0; i < 4; i++) free(dirs[i]);
    return rc;
}

char *dxl_session_own_engine(const dxl_session *s) { return dxl_path_join(s->app_dir, ENGINE_NAME); }

void dxl_session_set_engine(dxl_session *s, const char *path) {
    char *own = dxl_session_own_engine(s);
    int theirs = path && *path && strcmp(path, own) != 0;
    if (theirs) dxl_ini_set(s->ini, LAUNCHER, "Engine", path);
    else dxl_ini_remove(s->ini, LAUNCHER, "Engine");
    if (!s->engine_by_env) {
        free(s->engine);
        if (theirs) {
            s->engine = dxl_xstrdup(path);
        } else {
            s->engine = own;
            own = NULL;
        }
    }
    free(own);
    dxl_log("engine: %s", theirs ? path : "the launcher's own");
}

char *dxl_session_instance_id(const dxl_session *s) {
    size_t n = strlen(s->xdg.config) + 16;
    char *id = dxl_xmalloc(n);
    snprintf(id, n, "dxlauncher:%s", s->xdg.config);
    return id;
}

char *dxl_session_mods_dir(const dxl_session *s) {
    return dxl_path_join(s->xdg.data, "mods");
}

void dxl_session_mods(const dxl_session *s, const char *game_root, dxl_mod_list *l) {
    char *mods = dxl_session_mods_dir(s);
    dxl_mods_find(l, game_root, mods);
    free(mods);
    static char ids[64][DXL_PROFILE_ID_MAX + 1];
    size_t n = dxl_profiles_list(&s->xdg, ids, 64);
    if (n > 64) n = 64;
    for (size_t i = 0; i < n; i++) {
        dxl_profile p;
        if (dxl_profile_open(&p, &s->xdg, ids[i], NULL) != 0) continue;
        const char *dir = dxl_profile_get(&p, "Mod");
        dxl_mod m;
        if (dir && *dir && dxl_mod_check(dir, &m, NULL) == 0) {
            dxl_mod_list_add(l, &m);
            dxl_mod_free(&m);
        }
        dxl_profile_free(&p);
    }
}

/* The ini the audit of m reads its paths from, a profile's of m's
 * (core/mods.h, dxl_mod_audit_ini), written in the launcher's cache, one a
 * mod by its folder's hash; NULL where none is made, the audit then reading
 * the game's (bugs.md LCORE.45). Caller frees. */
static char *audit_ini(const dxl_session *s, const char *game_root, const dxl_mod *m) {
    char *system_dir = game_root ? dxl_path_resolve_ci(game_root, "System") : NULL;
    dxl_ini *ini = system_dir ? dxl_mod_audit_ini(system_dir, m) : NULL;
    free(system_dir);
    if (!ini) return NULL;
    uint32_t hash = 2166136261u;
    for (const unsigned char *c = (const unsigned char *)m->dir; *c; c++) hash = (hash ^ *c) * 16777619u;
    char *dir = dxl_path_join(s->xdg.cache, "audit");
    char name[32];
    snprintf(name, sizeof name, "mod-%08x.ini", (unsigned)hash);
    char *path = dxl_path_join(dir, name);
    dxl_err e;
    if (dxl_path_mkdirs(dir) != 0 || dxl_ini_save(ini, path, &e) != 0) {
        dxl_log("mods: the audit of %s reads the game's paths: its own not written", m->dir);
        free(path);
        path = NULL;
    }
    free(dir);
    dxl_ini_free(ini);
    return path;
}

char **dxl_session_audit_argv(const dxl_session *s, const char *game_root, const dxl_mod *m) {
    char **argv = dxl_xmalloc(5 * sizeof *argv);
    size_t n = strlen(m->system_dir) + 20;
    int k = 0;
    argv[k++] = dxl_xstrdup(s->engine);
    argv[k] = dxl_xmalloc(n);
    snprintf(argv[k++], n, "--audit-natives=%s", m->system_dir);
    char *ini = audit_ini(s, game_root, m);
    if (ini) {
        size_t len = strlen(ini) + 8;
        argv[k] = dxl_xmalloc(len);
        snprintf(argv[k++], len, "--ini=%s", ini);
        free(ini);
    }
    argv[k++] = dxl_xstrdup(game_root);
    argv[k] = NULL;
    return argv;
}

int dxl_session_audit_run(char *const *argv, const atomic_int *stop, dxl_mod_natives *n) {
    /* Room for a mod of many natives: an answer cut short is none. */
    size_t size = 1 << 17;
    char *out = dxl_xmalloc(size);
    int status = 0;
    dxl_err e = { "" };
    int rc = dxl_run_capture_until(argv, DXL_AUDIT_TIMEOUT_MS, stop, out, size, NULL, 0, &status, &e);
    if (rc != 0 || status != 0 || dxl_mod_natives_parse(out, n) != 0) {
        memset(n, 0, sizeof *n);
        dxl_log("mods: no audit of the natives of %s: %s", argv[1] + 16,
                rc == DXL_RUN_TIMED_OUT ? "no answer in time" : rc != 0 ? dxl_err_msg(&e)
                : status != 0 ? "the engine failed" : "no whole answer");
        rc = -1;
    } else {
        dxl_log("mods: %s: %d native(s) declared, %d the engine lacks", argv[1] + 16, n->declared, n->lacking);
    }
    free(out);
    return rc;
}

size_t dxl_session_mod_profiles(const dxl_session *s, const char *dir, char ids[][DXL_PROFILE_ID_MAX + 1],
                                size_t max) {
    static char all[64][DXL_PROFILE_ID_MAX + 1];
    size_t n = dxl_profiles_list(&s->xdg, all, 64), k = 0;
    if (n > 64) n = 64;
    for (size_t i = 0; i < n; i++) {
        dxl_profile p;
        if (dxl_profile_open(&p, &s->xdg, all[i], NULL) != 0) continue;
        const char *mod = dxl_profile_get(&p, "Mod");
        if (mod && !strcmp(mod, dir)) {
            if (k < max) snprintf(ids[k], DXL_PROFILE_ID_MAX + 1, "%.64s", all[i]);
            k++;
        }
        dxl_profile_free(&p);
    }
    return k;
}
