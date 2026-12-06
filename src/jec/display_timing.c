/* Display-only pacing; independent of game logic and saved state. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#include <errno.h>
#endif
#include "display_timing.h"

void
jec_display_pause(unsigned int milliseconds)
{
#ifndef _WIN32
    struct timespec pause_for;
    struct timespec remaining;
#endif

    if (milliseconds == 0)
        return;
#ifdef _WIN32
    Sleep(milliseconds);
#else
    pause_for.tv_sec = milliseconds / 1000;
    pause_for.tv_nsec = (long)(milliseconds % 1000) * 1000000L;
    while (nanosleep(&pause_for, &remaining) != 0)
    {
        if (errno != EINTR)
            break;
        pause_for = remaining;
    }
#endif
}

/* Shared timing used by startup and restored-file notices. */
void
jec_notice_pause(void)
{
    jec_display_pause(JEC_NOTICE_MS);
}
