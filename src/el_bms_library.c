// made by Claude

#define _DEFAULT_SOURCE

#include "el_bms.h"
#include "el_lib_async.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static el_bms_headers list;
static struct el_lib_async_mutex lock = EL_LIB_ASYNC_MUTEX_INIT;
static struct el_lib_async task;
static el_lib_async_atomic running;
static char root[512];

static int is_chart(const char *name)
{
    const char *dot = strrchr(name, '.');

    return dot && (!strcasecmp(dot, ".bms") || !strcasecmp(dot, ".bme") || !strcasecmp(dot, ".bml"));
}

static int is_dir(const char *path, const struct dirent *entry)
{
    struct stat st;

    if (entry->d_type != DT_UNKNOWN)
    {
        return entry->d_type == DT_DIR;
    }

    return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static void chart_add(const char *path)
{
    struct el_bms_header header;

    if (el_bms_header_read(path, &header))
    {
        return;
    }

    el_lib_async_mutex_lock(&lock);
    el_lib_vec_push(&list, header);
    el_lib_async_mutex_unlock(&lock);
}

static void walk(const char *dir)
{
    DIR *d = opendir(dir);
    struct dirent *entry;

    if (!d)
    {
        return;
    }

    while (el_lib_async_atomic_get(&running) && (entry = readdir(d)))
    {
        char path[512];

        if (entry->d_name[0] == '.')
        {
            continue;
        }

        if (snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name) >= (int)sizeof(path))
        {
            continue;
        }

        if (is_dir(path, entry))
        {
            walk(path);
        }
        else if (is_chart(entry->d_name))
        {
            chart_add(path);
        }
    }

    closedir(d);
}

static int scan(void *arg)
{
    (void)arg;

    walk(root);

    return 0;
}

int el_bms_library_start(const char *dir)
{
    if (el_lib_async_atomic_get(&running))
    {
        return 1;
    }

    snprintf(root, sizeof(root), "%s", dir);
    el_lib_vec_clear(&list);
    el_lib_async_atomic_set(&running, 1);

    if (el_lib_async_start(&task, scan, NULL))
    {
        el_lib_async_atomic_set(&running, 0);
        return 1;
    }

    return 0;
}

size_t el_bms_library_count(void)
{
    el_lib_async_mutex_lock(&lock);
    size_t count = list.len;
    el_lib_async_mutex_unlock(&lock);

    return count;
}

int el_bms_library_get(size_t index, struct el_bms_header *out)
{
    int missing = 1;

    el_lib_async_mutex_lock(&lock);

    if (index < list.len)
    {
        *out = list.ptr[index];
        missing = 0;
    }

    el_lib_async_mutex_unlock(&lock);

    return missing;
}

int el_bms_library_done(void)
{
    return el_lib_async_done(&task);
}

void el_bms_library_free(void)
{
    if (el_lib_async_atomic_swap(&running, 0))
    {
        el_lib_async_wait(&task);
    }

    el_lib_async_mutex_lock(&lock);
    el_lib_vec_free(&list);
    el_lib_async_mutex_unlock(&lock);
}
