/* The Xbox 360's file system, through xsdk's POSIX calls: a path's root is a
 * drive xsdk names -- game:/ (DXLauncher's own folder), hdd:/, usb0:/ ... --
 * or "/" for a device path; FATX keeps no links, no owner and no modes, and
 * a name of 42 characters at most. The home is the title's folder. rename
 * replaces a file as POSIX's does (xsdk:docs/HARDWARE.md, "Files renamed on
 * the console").
 */
#include "platform/fs.h"
#include "core/paths.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define XBOX_PATH_MAX 1024

/* "name:/" or "name:\", the drive's name letters and digits; else "/" */
size_t dxl_fs_root_len(const char *path) {
    if (!path) return 0;
    size_t i = 0;
    while ((path[i] >= 'a' && path[i] <= 'z') || (path[i] >= 'A' && path[i] <= 'Z') ||
           (path[i] >= '0' && path[i] <= '9'))
        i++;
    if (i > 0 && path[i] == ':') return path[i + 1] == '/' || path[i + 1] == '\\' ? i + 2 : i + 1;
    return path[0] == '/' ? 1 : 0;
}

int dxl_fs_is_absolute(const char *path) { return dxl_fs_root_len(path) > 0; }

const char *dxl_fs_home(void) { return "game:/"; }

char *dxl_fs_path(const char *outside) { return dxl_xstrdup(outside ? outside : ""); }

char *dxl_fs_stored(const char *dir, const char *leaf) {
    char *p = dxl_path_join(dir, leaf);
    struct stat st;
    if (stat(p, &st) == 0) return p;
    free(p);
    return NULL;
}

char *dxl_fs_self(void) { return dxl_xstrdup("game:/DXLauncher.xex"); }

/* No links to follow: the path as it is, if it is there */
char *dxl_fs_real(const char *path) {
    struct stat st;
    return path && stat(path, &st) == 0 ? dxl_xstrdup(path) : NULL;
}

char *dxl_fs_cwd(void) {
    char buf[XBOX_PATH_MAX];
    return getcwd(buf, sizeof buf) ? dxl_xstrdup(buf) : NULL;
}

int dxl_fs_mkdir(const char *path) { return mkdir(path, 0755); }

int dxl_fs_replace(const char *from, const char *to) { return rename(from, to); }

int dxl_fs_is_link(const char *path) {
    (void)path;
    return 0;
}

int dxl_fs_link_dir(const char *target, const char *link) {
    (void)target;
    (void)link;
    errno = EOPNOTSUPP; /* as a file system without links answers (core/profile.c) */
    return -1;
}

/* A title the console can start: a .xex that is there */
int dxl_fs_is_program(const char *path) {
    size_t n = path ? strlen(path) : 0;
    struct stat st;
    return n > 4 && !strcmp(path + n - 4, ".xex") && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

FILE *dxl_fs_open_log(const char *path) { return fopen(path, "ab"); }

/* A temporary a power cut left in dir: one of ours (.dxl-<hex>-<n>.tmp)
 * over a minute old, which no write still under way holds */
static void sweep_stale(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    time_t now = time(NULL);
    struct dirent *e;
    while ((e = readdir(d))) {
        const char *s = e->d_name;
        size_t n = strlen(s);
        if (strncmp(s, ".dxl-", 5) != 0 || n < 10 || strcmp(s + n - 4, ".tmp") != 0) continue;
        int ours = 1;
        for (const char *c = s + 5; c < s + n - 4; c++)
            if (!strchr("0123456789abcdef-", *c)) ours = 0;
        if (!ours) continue;
        size_t m = strlen(dir) + n + 2;
        char *full = dxl_xmalloc(m);
        snprintf(full, m, "%s/%s", dir, s);
        struct stat st;
        if (stat(full, &st) == 0 && S_ISREG(st.st_mode) && now - st.st_mtime > 60) unlink(full);
        free(full);
    }
    closedir(d);
}

/* Written beside it under a temporary name, then renamed over it, which
 * replaces it whole: a power cut leaves the old file or the new one, and a
 * temporary that the next write in the folder sweeps away. */
int dxl_fs_write_atomic(const char *path, const void *data, size_t len, dxl_err *err) {
    static _Atomic unsigned serial;
    char *dir = dxl_path_dirname(path);
    size_t n = strlen(dir) + 32;
    char *tmp = dxl_xmalloc(n);
    snprintf(tmp, n, "%s/.dxl-%lx-%u.tmp", dir, (unsigned long)time(NULL), atomic_fetch_add(&serial, 1u));
    int rc = -1;
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        dxl_err_set(err, "cannot write in %s: %s", dir, strerror(errno));
        goto out;
    }
    int ok = fwrite(data, 1, len, f) == len;
    ok = fflush(f) == 0 && ok;
    ok = fsync(fileno(f)) == 0 && ok;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        dxl_err_set(err, "cannot write %s: %s", path, strerror(errno));
        unlink(tmp);
        goto out;
    }
    if (rename(tmp, path) != 0) {
        dxl_err_set(err, "cannot replace %s: %s", path, strerror(errno));
        unlink(tmp);
        goto out;
    }
    sweep_stale(dir);
    rc = 0;
out:
    free(tmp);
    free(dir);
    return rc;
}

/* The drives xsdk names that hold something: a drive with nothing in it
 * fails to open */
char **dxl_fs_roots(void) {
    static const char *const drives[] = { "game:/", "hdd:/", "usb0:/", "usb1:/", "usb2:/", "mu0:/", "mu1:/", "dvd:/" };
    size_t count = sizeof drives / sizeof drives[0];
    char **roots = dxl_xmalloc((count + 1) * sizeof *roots);
    size_t k = 0;
    for (size_t i = 0; i < count; i++) {
        DIR *d = opendir(drives[i]);
        if (!d) continue;
        closedir(d);
        roots[k++] = dxl_xstrdup(drives[i]);
    }
    roots[k] = NULL;
    return roots;
}

void dxl_fs_roots_free(char **roots) {
    for (size_t i = 0; roots && roots[i]; i++) free(roots[i]);
    free(roots);
}

char *dxl_fs_temp_dir(void) { return dxl_xstrdup("game:/DXLauncher/tmp"); }

int dxl_fs_set_mtime(const char *path, long long when) {
    struct timeval tv[2] = { { when, 0 }, { when, 0 } };
    return utimes(path, tv);
}

/* Each file's writes are synced as it closes (dxl_fs_write_atomic); the
 * drive has no sync of its own to ask for */
int dxl_fs_sync_all(const char *path) {
    (void)path;
    return 0;
}

/* A folder's entries removed before it, each one closed first: xsdk cannot
 * remove an open folder */
int dxl_fs_remove_tree(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return errno == ENOENT ? 0 : -1;
    if (!S_ISDIR(st.st_mode)) return unlink(path);
    char *last = NULL;
    for (;;) {
        DIR *d = opendir(path);
        if (!d) break;
        char *child = NULL;
        struct dirent *e;
        while ((e = readdir(d))) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            child = dxl_path_join(path, e->d_name);
            break;
        }
        closedir(d);
        if (!child) break;
        /* The entry just removed listed again (a file another handle holds,
         * gone only as that closes): a failure, not a loop that never ends */
        int again = last && !strcmp(last, child);
        int rc = again ? -1 : dxl_fs_remove_tree(child);
        free(last);
        last = child;
        if (rc != 0) {
            free(last);
            return -1;
        }
    }
    free(last);
    return rmdir(path);
}
