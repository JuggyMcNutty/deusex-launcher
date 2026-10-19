/* The Xbox 360 has no trash, nor a file manager to put anything back from:
 * what the player deletes goes for good, once the page has asked. A
 * folder's entries go before it (dxl_fs_remove_tree); FATX keeps no links.
 */
#include "platform/delete.h"
#include "platform/fs.h"

#include <errno.h>
#include <string.h>
#include <sys/stat.h>

int dxl_delete(const char *path, dxl_err *err) {
    struct stat st;
    if (stat(path, &st) != 0) {
        dxl_err_set(err, "cannot delete %s: %s", path, strerror(errno));
        return -1;
    }
    if (dxl_fs_remove_tree(path) != 0) {
        dxl_err_set(err, "cannot delete %s whole: %s", path, strerror(errno));
        return -1;
    }
    return 0;
}
