#ifndef EL_LIB_ASYNC_H
#define EL_LIB_ASYNC_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

#define EL_LIB_ASYNC_MUTEX_INIT { PTHREAD_MUTEX_INITIALIZER }

typedef _Atomic int el_lib_async_atomic;
typedef _Atomic int64_t el_lib_async_atomic64;
typedef _Atomic unsigned long el_lib_async_atomic_size;

struct el_lib_async_mutex {
    pthread_mutex_t lock;
};

typedef int (*el_lib_async_fn)(void *arg);
typedef void (*el_lib_async_each_fn)(int index, void *arg);

struct el_lib_async {
    pthread_t               thread;
    el_lib_async_fn         fn;
    void                    *arg;
    int                     result;
    int                     started;
    el_lib_async_atomic     done;
};

int     el_lib_async_start(struct el_lib_async *task, el_lib_async_fn fn, void *arg);
int     el_lib_async_done(struct el_lib_async *task);
int     el_lib_async_wait(struct el_lib_async *task);

int     el_lib_async_cores(void);
void    el_lib_async_for(int count, el_lib_async_each_fn fn, void *arg);
void    el_lib_async_for_n(int count, int workers, el_lib_async_each_fn fn, void *arg);

void    el_lib_async_mutex_lock(struct el_lib_async_mutex *mutex);
int     el_lib_async_mutex_try(struct el_lib_async_mutex *mutex);
void    el_lib_async_mutex_unlock(struct el_lib_async_mutex *mutex);

int     el_lib_async_atomic_get(el_lib_async_atomic *value);
void    el_lib_async_atomic_set(el_lib_async_atomic *value, int set);
int     el_lib_async_atomic_add(el_lib_async_atomic *value, int add);
int     el_lib_async_atomic_swap(el_lib_async_atomic *value, int set);

int64_t el_lib_async_atomic64_get(el_lib_async_atomic64 *value);
void    el_lib_async_atomic64_set(el_lib_async_atomic64 *value, int64_t set);

unsigned long   el_lib_async_atomic_size_get(el_lib_async_atomic_size *value);
unsigned long   el_lib_async_atomic_size_acquire(el_lib_async_atomic_size *value);
void            el_lib_async_atomic_size_release(el_lib_async_atomic_size *value, unsigned long set);

#endif
