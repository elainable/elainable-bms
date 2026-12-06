#define _DEFAULT_SOURCE

#include "el_lib_async.h"
#include <unistd.h>

#define FOR_THREADS_MAX 16

struct for_job {
    el_lib_async_each_fn    fn;
    void                    *arg;
    int                     count;
    el_lib_async_atomic     next;
};

static void *task_run(void *arg)
{
    struct el_lib_async *task = arg;

    task->result = task->fn(task->arg);
    atomic_store(&task->done, 1);

    return NULL;
}

int el_lib_async_start(struct el_lib_async *task, el_lib_async_fn fn, void *arg)
{
    task->fn = fn;
    task->arg = arg;
    task->result = 1;
    atomic_store(&task->done, 0);
    task->started = !pthread_create(&task->thread, NULL, task_run, task);

    if (!task->started)
    {
        atomic_store(&task->done, 1);
    }

    return !task->started;
}

int el_lib_async_done(struct el_lib_async *task)
{
    return atomic_load(&task->done);
}

int el_lib_async_wait(struct el_lib_async *task)
{
    if (task->started)
    {
        pthread_join(task->thread, NULL);
        task->started = 0;
    }

    return task->result;
}

int el_lib_async_cores(void)
{
    long cores = sysconf(_SC_NPROCESSORS_ONLN);

    return cores < 1 ? 1 : cores > FOR_THREADS_MAX ? FOR_THREADS_MAX : (int)cores;
}

static void *for_run(void *arg)
{
    struct for_job *job = arg;
    int i;

    while ((i = atomic_fetch_add(&job->next, 1)) < job->count)
    {
        job->fn(i, job->arg);
    }

    return NULL;
}

void el_lib_async_for(int count, el_lib_async_each_fn fn, void *arg)
{
    el_lib_async_for_n(count, el_lib_async_cores(), fn, arg);
}

void el_lib_async_for_n(int count, int workers, el_lib_async_each_fn fn, void *arg)
{
    pthread_t threads[FOR_THREADS_MAX];
    struct for_job job = { .fn = fn, .arg = arg, .count = count, .next = 0 };
    int started = 0;

    if (workers < 1)
    {
        workers = 1;
    }

    if (workers > FOR_THREADS_MAX)
    {
        workers = FOR_THREADS_MAX;
    }

    if (workers > count)
    {
        workers = count;
    }

    for (int i = 1; i < workers; i++)
    {
        started += !pthread_create(&threads[started], NULL, for_run, &job);
    }

    for_run(&job);

    for (int i = 0; i < started; i++)
    {
        pthread_join(threads[i], NULL);
    }
}

void el_lib_async_mutex_lock(struct el_lib_async_mutex *mutex)
{
    pthread_mutex_lock(&mutex->lock);
}

int el_lib_async_mutex_try(struct el_lib_async_mutex *mutex)
{
    return !pthread_mutex_trylock(&mutex->lock);
}

void el_lib_async_mutex_unlock(struct el_lib_async_mutex *mutex)
{
    pthread_mutex_unlock(&mutex->lock);
}

int el_lib_async_atomic_get(el_lib_async_atomic *value)
{
    return atomic_load(value);
}

void el_lib_async_atomic_set(el_lib_async_atomic *value, int set)
{
    atomic_store(value, set);
}

int el_lib_async_atomic_add(el_lib_async_atomic *value, int add)
{
    return atomic_fetch_add(value, add);
}

int el_lib_async_atomic_swap(el_lib_async_atomic *value, int set)
{
    return atomic_exchange(value, set);
}

int64_t el_lib_async_atomic64_get(el_lib_async_atomic64 *value)
{
    return atomic_load(value);
}

void el_lib_async_atomic64_set(el_lib_async_atomic64 *value, int64_t set)
{
    atomic_store(value, set);
}

unsigned long el_lib_async_atomic_size_get(el_lib_async_atomic_size *value)
{
    return atomic_load_explicit(value, memory_order_relaxed);
}

unsigned long el_lib_async_atomic_size_acquire(el_lib_async_atomic_size *value)
{
    return atomic_load_explicit(value, memory_order_acquire);
}

void el_lib_async_atomic_size_release(el_lib_async_atomic_size *value, unsigned long set)
{
    atomic_store_explicit(value, set, memory_order_release);
}
