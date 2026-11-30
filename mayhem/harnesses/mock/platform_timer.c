/*
 * Platform timer layer for the harness: identical to upstream's platform/linux/platform_timer.c
 * except platform_timer_usleep() does not sleep. The client only sleeps to yield the CPU to other
 * threads (mqtt_yield, reconnect back-off); with the yield loop run synchronously there are none,
 * and a 10 ms sleep per packet would dominate every execution.
 */
#include "platform_timer.h"

void platform_timer_init(platform_timer_t *timer)
{
    timer->time = (struct timeval){0, 0};
}

void platform_timer_cutdown(platform_timer_t *timer, unsigned int timeout)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    struct timeval interval = {timeout / 1000, (timeout % 1000) * 1000};
    timeradd(&now, &interval, &timer->time);
}

char platform_timer_is_expired(platform_timer_t *timer)
{
    struct timeval now, res;
    gettimeofday(&now, NULL);
    timersub(&timer->time, &now, &res);
    return ((res.tv_sec < 0) || (res.tv_sec == 0 && res.tv_usec <= 0));
}

int platform_timer_remain(platform_timer_t *timer)
{
    struct timeval now, res;
    gettimeofday(&now, NULL);
    timersub(&timer->time, &now, &res);
    return (res.tv_sec < 0) ? 0 : res.tv_sec * 1000 + res.tv_usec / 1000;
}

unsigned long platform_timer_now(void)
{
    return (unsigned long)time(NULL);
}

void platform_timer_usleep(unsigned long usec)
{
    (void)usec;
}
