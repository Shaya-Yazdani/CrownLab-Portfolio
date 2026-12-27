#ifndef CROWNLAB_TIMING_H
#define CROWNLAB_TIMING_H

/* The two clocks have unrelated origins. A failed reading invalidates only
   its own interval. Short runs can legitimately consume zero CPU ticks. */
typedef struct {
    double cpu_seconds;
    double wall_seconds;
} TimingSample;

#ifdef _WIN32
#include <stdint.h>
#include <windows.h>

static inline uint64_t process_ticks(FILETIME value) {
    return ((uint64_t)value.dwHighDateTime << 32) | value.dwLowDateTime;
}

static inline TimingSample timing_sample(void) {
    TimingSample sample = {-1.0, -1.0};
    FILETIME creation, exit_time, kernel, user;
    LARGE_INTEGER counter, frequency;
    if (QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0 &&
        QueryPerformanceCounter(&counter)) {
        sample.wall_seconds = (double)counter.QuadPart / (double)frequency.QuadPart;
    }
    /* Windows CRT clock() includes time spent sleeping. Process FILETIMEs
       instead account for kernel and user work in 100-nanosecond units. */
    if (GetProcessTimes(GetCurrentProcess(), &creation, &exit_time, &kernel, &user)) {
        sample.cpu_seconds = (double)(process_ticks(kernel) + process_ticks(user)) / 1e7;
    }
    return sample;
}
#else
#include <time.h>

static inline double read_clock_seconds(clockid_t source) {
    struct timespec value;
    if (clock_gettime(source, &value) != 0) return -1.0;
    return (double)value.tv_sec + (double)value.tv_nsec / 1e9;
}

static inline TimingSample timing_sample(void) {
    TimingSample sample;
    sample.wall_seconds = read_clock_seconds(CLOCK_MONOTONIC);
    sample.cpu_seconds = read_clock_seconds(CLOCK_PROCESS_CPUTIME_ID);
    return sample;
}
#endif

static inline double timing_difference(double start, double end) {
    return start >= 0.0 && end >= start ? end - start : -1.0;
}

static inline TimingSample timing_since(TimingSample start) {
    TimingSample end = timing_sample();
    return (TimingSample){
        timing_difference(start.cpu_seconds, end.cpu_seconds),
        timing_difference(start.wall_seconds, end.wall_seconds)
    };
}

#endif
