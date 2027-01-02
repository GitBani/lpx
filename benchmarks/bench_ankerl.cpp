#include "benches.hpp"

#include <ankerl/unordered_dense.h>
#include <benchmark/benchmark.h>

using AnkerlU64 = ankerl::unordered_dense::map<std::uint64_t, std::size_t>;
using AnkerlStr = ankerl::unordered_dense::map<std::string, std::size_t>;

DECLARE_BENCHES(AnkerlU64);
DECLARE_BENCHES(AnkerlStr);

BENCHMARK_MAIN();
