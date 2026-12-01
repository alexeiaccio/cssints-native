// The bench's percentiles (desktop/bench_stats.h): nearest rank, a sort that does not need the samples in order, and
// the edges a scene reaches (one draw, a hundred, a percentile of 0 or 100).
#include "bench_stats.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    const uint64_t one[] = {10};
    assert(Clay_BenchRank(one, 0, 50) == 0);
    assert(Clay_BenchRank(one, 1, 0) == 10 && Clay_BenchRank(one, 1, 50) == 10 && Clay_BenchRank(one, 1, 100) == 10);

    uint64_t three[] = {3, 1, 2};
    Clay_BenchSort(three, 3);
    assert(three[0] == 1 && three[1] == 2 && three[2] == 3);
    assert(Clay_BenchRank(three, 3, 0) == 1);
    assert(Clay_BenchRank(three, 3, 50) == 2);
    assert(Clay_BenchRank(three, 3, 95) == 3);
    assert(Clay_BenchRank(three, 3, 100) == 3);

    uint64_t hundred[100];
    for (int i = 0; i < 100; i++) hundred[i] = (uint64_t)(100 - i); // descending, so the sort is exercised
    Clay_BenchSort(hundred, 100);
    assert(Clay_BenchRank(hundred, 100, 0) == 1);
    assert(Clay_BenchRank(hundred, 100, 50) == 50);
    assert(Clay_BenchRank(hundred, 100, 95) == 95);
    assert(Clay_BenchRank(hundred, 100, 100) == 100);

    // 20 samples: the 95th is the 19th, the 50th the 10th - nearest rank, not interpolation
    uint64_t twenty[20];
    for (int i = 0; i < 20; i++) twenty[i] = (uint64_t)(i + 1);
    Clay_BenchSort(twenty, 20);
    assert(Clay_BenchRank(twenty, 20, 50) == 10);
    assert(Clay_BenchRank(twenty, 20, 95) == 19);

    printf("ok  bench_stats: nearest rank on 1, 3, 20 and 100 samples\n");
    return 0;
}
