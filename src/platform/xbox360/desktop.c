/* The Xbox 360 has no app menu to add the launcher to: the dashboard lists
 * a title by its folder. Nothing installed, nothing to remove.
 */
#include "platform/desktop.h"

#include <stdlib.h>

const int dxl_desktop_icon_sizes[] = { 0 };
const int dxl_desktop_icon_count = 0;

char *dxl_desktop_entry_path(const char *data_home) {
    (void)data_home;
    return NULL;
}

char *dxl_desktop_icon_path(const char *data_home, int px) {
    (void)data_home;
    (void)px;
    return NULL;
}

char *dxl_desktop_exec(const char *program) {
    (void)program;
    return NULL;
}

int dxl_desktop_install(const char *data_home, const char *template_path, const char *program, dxl_err *err) {
    (void)data_home;
    (void)template_path;
    (void)program;
    dxl_err_set(err, "the console has no app menu");
    return -1;
}

int dxl_desktop_remove(const char *data_home, dxl_err *err) {
    (void)data_home;
    (void)err;
    return 0;
}

int dxl_desktop_installed(const char *data_home, const char *program) {
    (void)data_home;
    (void)program;
    return DXL_DESKTOP_NONE;
}
