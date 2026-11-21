/* Where the game is on the Xbox 360, in this order: the Game folder beside
 * DXLauncher's title (game:/Game, where Port Ex Machina's deploy --game
 * copies it), then each of the console's drives that xsdk names -- the hard
 * disk's data partition, the USB drives, the memory units and the disc --
 * where a player copies it, its top and a folder down, as a Windows drive's
 * installers put it. No store installs Deus Ex there, and no folder is
 * walked down blindly. A drive with nothing in it is no place. The looking
 * is core/finder.c's.
 */
#include "core/finder_places.h"
#include "core/paths.h"
#include "platform/fs.h"

#include <stdlib.h>

#define FOUND_APP   "beside DXLauncher"
#define FOUND_DRIVE "on a drive"

/* This console's own places: a home given (a test's) has none of them, as
 * core/finder.h has it; media is then the drives' tops to look on, if any. */
static const char *const own_drives[] = { "hdd:/", "usb0:/", "usb1:/", "usb2:/", "mu0:/", "mu1:/", "dvd:/", NULL };

void dxl_finder_setup(finder *f, const dxl_finder_where *w) {
    int own = !w->home;
    f->home = w->home ? w->home : dxl_fs_home();
    f->config = w->config_home;
    f->data = w->data_home;
    f->wineprefix = NULL;
    f->media = w->media ? w->media : own ? own_drives : NULL;
    f->mounts = NULL;
}

void dxl_finder_places(finder *f) {
    if (f->media == own_drives)
        dxl_finder_add(f, FOUND_APP, "game:/Game", 0);
    for (size_t i = 0; f->media && f->media[i] && !dxl_finder_stopped(f); i++) {
        dxl_finder_drive(f, FOUND_DRIVE, f->media[i]);
        dxl_finder_within(f, FOUND_DRIVE, f->media[i], 1);
    }
}
