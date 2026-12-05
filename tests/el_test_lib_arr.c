#ifdef EL_TEST_LIB_ARR

#include "el_lib_arr.h"
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    printf("ELAINABLE BMS TEST LIB ARR\n");

    int a[5] = { 1, 2, 3, 4, 5 };
    int b[5] = { 10, 20, 30, 40, 50 };
    float f[4];
    int sum = 0;

    printf("len: %zu (expect 5)\n", el_lib_arr_len(a));

    el_lib_arr_add(a, b, el_lib_arr_len(a));
    printf("add: %d %d %d %d %d (expect 11 22 33 44 55)\n", a[0], a[1], a[2], a[3], a[4]);

    el_lib_arr_sub(a, b, el_lib_arr_len(a));
    printf("sub: %d %d %d %d %d (expect 1 2 3 4 5)\n", a[0], a[1], a[2], a[3], a[4]);

    el_lib_arr_scale(a, el_lib_arr_len(a), 3);
    printf("scale: %d %d %d %d %d (expect 3 6 9 12 15)\n", a[0], a[1], a[2], a[3], a[4]);

    el_lib_arr_sum(a, el_lib_arr_len(a), sum);
    printf("sum: %d (expect 45)\n", sum);

    el_lib_arr_fill(f, el_lib_arr_len(f), 0.5f);
    printf("fill: %.1f %.1f %.1f %.1f (expect 0.5 x4)\n", f[0], f[1], f[2], f[3]);

    el_lib_arr_each(i, el_lib_arr_len(f))
    {
        f[i] += (float)i;
    }
    printf("each: %.1f %.1f %.1f %.1f (expect 0.5 1.5 2.5 3.5)\n", f[0], f[1], f[2], f[3]);

    return 0;
}

#endif
