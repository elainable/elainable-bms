#ifndef EL_LIB_ARR_H
#define EL_LIB_ARR_H

#include <stddef.h>

#define el_lib_arr_len(a) (sizeof(a) / sizeof(*(a)))

#define el_lib_arr_each(i, n) for (size_t i = 0; i < (size_t)(n); i++)

#define el_lib_arr_fill(a, n, value) do {                                       \
    el_lib_arr_each(el_lib_arr_i, n)                                            \
    {                                                                           \
        (a)[el_lib_arr_i] = (value);                                            \
    }                                                                           \
} while (0)

#define el_lib_arr_add(dst, src, n) do {                                        \
    el_lib_arr_each(el_lib_arr_i, n)                                            \
    {                                                                           \
        (dst)[el_lib_arr_i] += (src)[el_lib_arr_i];                             \
    }                                                                           \
} while (0)

#define el_lib_arr_sub(dst, src, n) do {                                        \
    el_lib_arr_each(el_lib_arr_i, n)                                            \
    {                                                                           \
        (dst)[el_lib_arr_i] -= (src)[el_lib_arr_i];                             \
    }                                                                           \
} while (0)

#define el_lib_arr_scale(a, n, k) do {                                          \
    el_lib_arr_each(el_lib_arr_i, n)                                            \
    {                                                                           \
        (a)[el_lib_arr_i] *= (k);                                               \
    }                                                                           \
} while (0)

#define el_lib_arr_sum(a, n, out) do {                                          \
    el_lib_arr_each(el_lib_arr_i, n)                                            \
    {                                                                           \
        (out) += (a)[el_lib_arr_i];                                             \
    }                                                                           \
} while (0)

#endif
