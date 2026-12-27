#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "ga.h"
#include "timing.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>

static bool idle_for_quarter_second(void) {
#ifdef _WIN32
    Sleep(250);
#else
    struct timespec delay = {0, 250000000L};
    while (nanosleep(&delay, &delay) != 0) {
        if (errno != EINTR) return false;
    }
#endif
    return true;
}

int main(void) {
    TimingSample start = timing_sample();
    bool slept = idle_for_quarter_second();
    TimingSample idle = timing_since(start);
    /* Allow for clock granularity and scheduling delays. A wall clock used
       for both fields would incorrectly charge the full sleep to the CPU. */
    bool idle_ok = slept && isfinite(idle.wall_seconds) && idle.wall_seconds >= 0.20 &&
                   idle.cpu_seconds >= 0.0 && idle.cpu_seconds < idle.wall_seconds / 2.0;
    printf("C01 | 250 ms sleep advances elapsed time with little CPU | "
           "cpu=%.9f wall=%.9f | %s\n",
           idle.cpu_seconds, idle.wall_seconds, idle_ok ? "PASS" : "FAIL");

    /* Exercise the real Result fields with the first R/N=32 configuration.
       Accumulate multiple calls to allow for coarse process CPU accounting. */
    const Config config = {
        .method=RANDOM_SEARCH, .mutation=SWAP, .n=32, .population=80,
        .generations=100000, .budget=80000, .crossover=.9, .mutation_rate=.15,
        .elite=2, .tournament=3, .seed=20261214
    };
    bool work_ok = true;
    double cpu = 0.0, wall = 0.0;
    int runs = 0;
    start = timing_sample();
    while (work_ok && runs < 8 && cpu < 0.08) {
        Result result;
        work_ok = solve(&config, &result, NULL) &&
                  isfinite(result.seconds) && result.seconds >= 0.0 &&
                  isfinite(result.wall_seconds) && result.wall_seconds >= 0.0;
        cpu += result.seconds;
        wall += result.wall_seconds;
        runs++;
        result_free(&result);
    }
    TimingSample total = timing_since(start);
    work_ok = work_ok && cpu > 0.0 && wall > 0.0 &&
              cpu <= total.cpu_seconds + 1e-6 && wall <= total.wall_seconds + 1e-6;
    printf("C02 | solver reports positive CPU and elapsed time under load | "
           "runs=%d cpu=%.9f wall=%.9f | %s\n",
           runs, cpu, wall, work_ok ? "PASS" : "FAIL");
    return idle_ok && work_ok ? 0 : 1;
}
