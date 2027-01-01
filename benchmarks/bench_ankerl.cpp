#include "benches.hpp"

#include <ankerl/unordered_dense.h>
#include <benchmark/benchmark.h>

using AnkerlU64 = ankerl::unordered_dense::map<std::uint64_t, std::size_t>;
using AnkerlStr = ankerl::unordered_dense::map<std::string, std::size_t>;

BENCHMARK_TEMPLATE(BM_Build_Destroy, AnkerlU64)
    ->Apply(octave_sizes)
    ->UseRealTime()
    ->Unit(benchmark::kNanosecond)
    ->Repetitions(reps);
BENCHMARK_TEMPLATE(BM_Build_Destroy, AnkerlStr)
    ->Apply(octave_sizes)
    ->UseRealTime()
    ->Unit(benchmark::kNanosecond)
    ->Repetitions(reps);

BENCHMARK_TEMPLATE(BM_Find, AnkerlU64)
    ->Apply(octave_sizes)
    ->UseRealTime()
    ->Unit(benchmark::kNanosecond)
    ->Repetitions(reps);
BENCHMARK_TEMPLATE(BM_Find, AnkerlStr)
    ->Apply(octave_sizes)
    ->UseRealTime()
    ->Unit(benchmark::kNanosecond)
    ->Repetitions(reps);

BENCHMARK_MAIN();
