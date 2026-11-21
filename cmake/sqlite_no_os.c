/* SQLite without an operating-system layer (cmake/sqlite.cmake,
 * DXL_PORT_SQLITE_NO_OS): no VFS registered, so sqlite3_open_v2 fails and
 * the finder passes the games database by. */
#include "sqlite3.h"

int sqlite3_os_init(void)
{
    return SQLITE_OK;
}

int sqlite3_os_end(void)
{
    return SQLITE_OK;
}
