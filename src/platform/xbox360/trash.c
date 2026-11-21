/* The Xbox 360 has no trash: no trash takes anything, so what the player
 * deletes goes for good, once they have said so (for_good, as the Smart
 * Pro's launcher deletes); without it nothing is done.
 */
#include "platform/trash.h"
#include "platform/fs.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

const char *dxl_trash_test_top = NULL;
uint64_t (*dxl_trash_test_mount)(const char *path) = NULL;
int (*dxl_trash_test_move)(const char *from, const char *to) = NULL;

int dxl_trash_can(const char *path, const char *data_home) {
    (void)path;
    (void)data_home;
    return 0;
}

int dxl_trash(const char *path, const char *data_home, char *name, size_t name_size, dxl_err *err) {
    (void)data_home;
    if (name && name_size) name[0] = '\0';
    dxl_err_set(err, "%s: the console has no trash", path);
    return -1;
}

int dxl_trash_undo(const char *data_home, const char *name, const char *path, dxl_err *err) {
    (void)data_home;
    (void)name;
    dxl_err_set(err, "%s: the console has no trash", path);
    return -1;
}

int dxl_trash_all(char *const paths[], int n, const char *data_home, dxl_err *err) {
    (void)paths;
    (void)n;
    (void)data_home;
    dxl_err_set(err, "the console has no trash");
    return -1;
}

int dxl_trash_or_delete(char *const paths[], int n, const char *data_home, int for_good, char *why,
                        size_t why_size, dxl_err *err) {
    (void)data_home;
    size_t used = 0;
    if (why && why_size) why[0] = '\0';
    for (int i = 0; i < n && why; i++) {
        int w = snprintf(why + used, used < why_size ? why_size - used : 0, "%s: the console has no trash\n", paths[i]);
        if (w > 0) used += (size_t)w;
    }
    if (!for_good) return DXL_TRASH_NONE;
    for (int i = 0; i < n; i++) {
        if (dxl_fs_remove_tree(paths[i]) != 0) {
            dxl_err_set(err, "%s not removed whole: %s", paths[i], strerror(errno));
            return 1;
        }
    }
    return 0;
}
