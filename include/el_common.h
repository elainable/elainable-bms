#ifndef EL_COMMON_H
#define EL_COMMON_H

#include <stdio.h>  // IWYU pragma: keep
#include <stdlib.h> // IWYU pragma: keep

#define EL_VEC(T) struct {      \
    T       *ptr;               \
    size_t  len;                \
    size_t  cap;                \
}

#define el_vec_grow(v)                                                  \
    ((v)->len < (v)->cap ? 0 :                                          \
        (                                                               \
         (v)->cap = (v)->cap ? (v)->cap * 2 : 8,                        \
         (v)->ptr = realloc((v)->ptr, (v)->cap * sizeof(*(v)->ptr)),    \
         (v)->ptr ? 0 : (abort(), 1)                                    \
        )                                                               \
     )

#define el_vec_push(v, x) (el_vec_grow(v),(v)->ptr[(v)->len++] = (x))
#define el_vec_pop(v)     ((v)->ptr[--(v)->len])
#define el_vec_clear(v)   ((v)->len = 0)
#define el_vec_free(v) do {         \
    free((v)->ptr);                 \
    (v)->ptr = NULL;                \
    (v)->len = 0;                   \
    (v)->cap = 0;                   \
} while (0)

#define el_vec_debug(v, fmt) do {                                           \
    size_t el_vec_debug_i;                                                  \
    fprintf(stderr, "%s: len=%zu cap=%zu [", #v, (v)->len, (v)->cap);       \
    for (el_vec_debug_i = 0; el_vec_debug_i < (v)->len; el_vec_debug_i++)   \
    {                                                                       \
        fprintf(stderr, el_vec_debug_i ? ", " fmt : fmt,                    \
                (v)->ptr[el_vec_debug_i]);                                  \
    }                                                                       \
    fprintf(stderr, "]\n");                                                 \
} while (0)

#define el_math_clemp(n, min, max) (n < min ? min : (n > max ? max : n))

#endif
