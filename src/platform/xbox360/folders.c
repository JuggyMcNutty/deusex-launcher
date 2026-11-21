/* Where the launcher keeps its files on the Xbox 360: a folder of its own
 * beside its title, game:/DXLauncher, its settings, data, state and cache
 * each a folder there; no XDG, and no dot-folders strewn over the drive.
 */
#include "platform/folders.h"
#include "core/paths.h"

#include <stdlib.h>
#include <string.h>

#define XBOX_APP_HOME "game:/DXLauncher"

int dxl_app_folders_get(const char *app, dxl_app_folders *f, dxl_err *err) {
    (void)app;
    (void)err;
    memset(f, 0, sizeof *f);
    f->data_home = dxl_xstrdup(XBOX_APP_HOME);
    f->config = dxl_path_join(XBOX_APP_HOME, "config");
    f->data = dxl_path_join(XBOX_APP_HOME, "data");
    f->state = dxl_path_join(XBOX_APP_HOME, "state");
    f->cache = dxl_path_join(XBOX_APP_HOME, "cache");
    return 0;
}

void dxl_app_folders_free(dxl_app_folders *f) {
    if (!f) return;
    free(f->config);
    free(f->data);
    free(f->state);
    free(f->cache);
    free(f->data_home);
    memset(f, 0, sizeof *f);
}
