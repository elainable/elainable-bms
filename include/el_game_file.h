// made by Claude

#ifndef EL_GAME_FILE_H
#define EL_GAME_FILE_H

#include <stddef.h>

struct el_game_file {
    char    *data;
    size_t  size;
};

struct el_game_file_async;

int                         el_game_file_load(const char *path, struct el_game_file *file);
void                        el_game_file_free(struct el_game_file *file);

struct el_game_file_async   *el_game_file_load_async(const char *path);
int                         el_game_file_async_done(struct el_game_file_async *task);
int                         el_game_file_async_wait(struct el_game_file_async *task, struct el_game_file *file);

#endif
