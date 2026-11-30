/*
 * Mock of the platform porting layer's thread API (upstream: platform/linux/platform_thread.c).
 * mqtt_connect() registers its yield thread here; instead of a pthread, the harness runs the entry
 * synchronously on the fuzzing thread once it has issued its subscriptions, so every input is
 * processed deterministically and to completion.
 */
#include <stdlib.h>
#include "platform_thread.h"
#include "platform_memory.h"
#include "fuzz_broker.h"

void (*fuzz_thread_entry)(void *);
void *fuzz_thread_param;

platform_thread_t *platform_thread_init(const char *name, void (*entry)(void *), void * const param,
                                        unsigned int stack_size, unsigned int priority, unsigned int tick)
{
    platform_thread_t *thread;
    (void)name; (void)stack_size; (void)priority; (void)tick;
    thread = platform_memory_calloc(1, sizeof(platform_thread_t));
    if (thread == NULL)
        return NULL;
    fuzz_thread_entry = entry;
    fuzz_thread_param = param;
    return thread;
}

void platform_thread_startup(platform_thread_t *thread) { (void)thread; }
void platform_thread_stop(platform_thread_t *thread) { (void)thread; }
void platform_thread_start(platform_thread_t *thread) { (void)thread; }

void platform_thread_destroy(platform_thread_t *thread)
{
    if (thread != NULL)
        platform_memory_free(thread);
}
