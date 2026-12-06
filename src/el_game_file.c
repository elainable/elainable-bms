// made by Claude

#include "el_game_file.h"
#include "el_lib_async.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct el_game_file_async {
    struct el_lib_async task;
    struct el_game_file file;
    char                path[];
};

int el_game_file_load(const char *path, struct el_game_file *file)
{
    FILE *f;
    long size;

    file->data = NULL;
    file->size = 0;

    if (!path || !(f = fopen(path, "rb")))
    {
        return 1;
    }

    if (fseek(f, 0, SEEK_END) || (size = ftell(f)) < 0 || fseek(f, 0, SEEK_SET))
    {
        fclose(f);
        return 1;
    }

    file->data = malloc((size_t)size + 1);

    if (!file->data || fread(file->data, 1, (size_t)size, f) != (size_t)size)
    {
        fclose(f);
        el_game_file_free(file);
        return 1;
    }

    fclose(f);
    file->data[size] = '\0';
    file->size = (size_t)size;

    return 0;
}

void el_game_file_free(struct el_game_file *file)
{
    free(file->data);
    file->data = NULL;
    file->size = 0;
}

static int async_run(void *arg)
{
    struct el_game_file_async *task = arg;

    return el_game_file_load(task->path, &task->file);
}

struct el_game_file_async *el_game_file_load_async(const char *path)
{
    size_t len = path ? strlen(path) : 0;
    struct el_game_file_async *task;

    if (!path || !(task = calloc(1, sizeof(*task) + len + 1)))
    {
        return NULL;
    }

    memcpy(task->path, path, len + 1);

    if (el_lib_async_start(&task->task, async_run, task))
    {
        free(task);
        return NULL;
    }

    return task;
}

int el_game_file_async_done(struct el_game_file_async *task)
{
    return !task || el_lib_async_done(&task->task);
}

int el_game_file_async_wait(struct el_game_file_async *task, struct el_game_file *file)
{
    int result;

    if (!task)
    {
        if (file)
        {
            file->data = NULL;
            file->size = 0;
        }

        return 1;
    }

    result = el_lib_async_wait(&task->task);

    if (file)
    {
        *file = task->file;
    }
    else
    {
        el_game_file_free(&task->file);
    }

    free(task);

    return result;
}
