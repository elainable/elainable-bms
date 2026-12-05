#ifndef EL_DEBUG_H
#define EL_DEBUG_H

#ifdef EL_DEBUG

#include <stdio.h> // IWYU pragma: keep

#define EL_DEBUG_LOG(level, ...) do {                               \
    fprintf(stderr, "%-7s " __FILE__ ":%d: ", level, __LINE__);     \
    fprintf(stderr, __VA_ARGS__);                                   \
    fputc('\n', stderr);                                            \
} while (0)

#else

#define EL_DEBUG_LOG(level, ...) do { } while (0)

#endif

#define debug_info(...)  EL_DEBUG_LOG("[INFO]", __VA_ARGS__)
#define debug_warn(...)  EL_DEBUG_LOG("[WARN]", __VA_ARGS__)
#define debug_error(...) EL_DEBUG_LOG("[ERROR]", __VA_ARGS__)

#endif
