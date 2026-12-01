// Percentiles for the numbers a bench prints: a frame's cost is the p95, not the mean — one slow frame in twenty is
// what a person sees, and an average over a machine that drifted hides it. Nearest rank: the sample at or below which
// pct % of the samples lie, so p50 of {1, 2, 3} is 2 and p95 of a hundred samples is the 95th.
#ifndef CSSINTS_BENCH_STATS_H
#define CSSINTS_BENCH_STATS_H

#include <stdint.h>
#include <stdlib.h>

static inline int Clay_BenchByTime(const void *a, const void *b)
{
    const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

/** Sorts samples in place: Clay_BenchRank needs it, and a caller asking for two percentiles sorts once. */
static inline void Clay_BenchSort(uint64_t *ns, int n)
{
    if (n > 1) qsort(ns, (size_t)n, sizeof *ns, Clay_BenchByTime);
}

/** The p-th percentile (0..100) of sorted samples, or 0 for none. */
static inline uint64_t Clay_BenchRank(const uint64_t *sorted, int n, int pct)
{
    if (n <= 0) return 0;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int rank = (int)(((long long)pct * n + 99) / 100); // ceil(pct * n / 100)
    if (rank < 1) rank = 1;
    if (rank > n) rank = n;
    return sorted[rank - 1];
}

#endif
