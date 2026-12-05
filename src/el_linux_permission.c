#define _DEFAULT_SOURCE /* setgroups */

#include <grp.h>
#include <stdlib.h>
#include <unistd.h>
#include "el_linux.h"
#include "el_debug.h"

int el_linux_root_drop(void)
{
    const char *uid_str = getenv("SUDO_UID");
    const char *gid_str = getenv("SUDO_GID");

    uid_t uid;
    gid_t gid;

    if (geteuid() != 0)
    {
        debug_warn("root drop: not running as root, skipped");
        return 0;
    }

    if (!uid_str || !gid_str)
    {
        return 1;
    }

    uid = (uid_t)strtoul(uid_str, NULL, 10);
    gid = (gid_t)strtoul(gid_str, NULL, 10);

    debug_info("root drop: to uid %d gid %d", (int)uid, (int)gid);

    if (uid == 0 || setgroups(0, NULL) < 0 || setgid(gid) < 0 || setuid(uid) < 0)
    {
        return 1;
    }

    return !setuid(0);
}
