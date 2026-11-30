/*
 * Platform memory layer for the client harness (upstream: platform/linux/platform_memory.c, which is
 * plain malloc/calloc/free). Here platform_memory_alloc() returns zeroed memory.
 *
 * Why: mqtt_deliver_message() does memset(message->payload, 0, strlen(message->payload)) on a
 * payload that is not NUL-terminated inside the malloc'd read buffer, so with uninitialized memory
 * every PUBLISH strlen()s off the end of the buffer and every input stops at its first PUBLISH.
 * With a zeroed buffer the over-read still happens whenever the bytes after the payload are
 * non-zero up to the end of the 1024-byte buffer (e.g. a packet that fills it), so the bug stays
 * reachable while the fuzzer can explore what follows a PUBLISH. The bug is reported in the PR.
 */
#include <stdlib.h>
#include "platform_memory.h"

void *platform_memory_alloc(size_t size)
{
    return calloc(1, size);
}

void *platform_memory_calloc(size_t num, size_t size)
{
    return calloc(num, size);
}

void platform_memory_free(void *ptr)
{
    free(ptr);
}
