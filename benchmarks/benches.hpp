#include <benchmark/benchmark.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <random>
#include <string>

constexpr int reps = 3;

inline void octave_sizes(benchmark::Benchmark* b) {
  for (int i = 0; i < 5; ++i)
    b->Arg(static_cast<std::int64_t>(1'000'000 * std::pow(2.0, i / 5.0)));
}

#define DECLARE_BENCHES(type)                                                                      \
  BENCHMARK_TEMPLATE(BM_Build_Destroy, type)                                                       \
      ->Apply(octave_sizes)                                                                        \
      ->UseRealTime()                                                                              \
      ->Unit(benchmark::kNanosecond)                                                               \
      ->Repetitions(reps);                                                                         \
  BENCHMARK_TEMPLATE(BM_Find, type)                                                                \
      ->Apply(octave_sizes)                                                                        \
      ->UseRealTime()                                                                              \
      ->Unit(benchmark::kNanosecond)                                                               \
      ->Repetitions(reps);                                                                         \
  BENCHMARK_TEMPLATE(BM_Churn, type)                                                               \
      ->Apply(octave_sizes)                                                                        \
      ->UseRealTime()                                                                              \
      ->Unit(benchmark::kNanosecond)                                                               \
      ->Repetitions(reps);                                                                         \
  BENCHMARK_TEMPLATE(BM_Iterate, type)                                                             \
      ->Apply(octave_sizes)                                                                        \
      ->UseRealTime()                                                                              \
      ->Unit(benchmark::kNanosecond)                                                               \
      ->Repetitions(reps)

namespace detail {

constexpr std::size_t per_iter = 10'000'000;

constexpr std::uint64_t kPresentRange = 0;
constexpr std::uint64_t kPresentSeed = 1;
constexpr std::uint64_t kAbsentRange = std::uint64_t{1} << 63;
constexpr std::uint64_t kAbsentSeed = 2;
constexpr std::uint64_t kSpareRange = std::uint64_t{1} << 62;
constexpr std::uint64_t kSpareSeed = 3;

inline bool const allocator_tamed = [] {
  constexpr int limit = 64 * 1024 * 1024; // 64 MiB
  mallopt(M_MMAP_THRESHOLD, limit);       // below this: use the heap, not mmap
  mallopt(M_TRIM_THRESHOLD, limit);       // keep up to this much free at the top
  return true;
}();

inline std::string make_string_key(std::uint64_t k) {
  auto const spread = (k * 0x9E3779B97F4A7C15ULL) >> 56; // 0..255
  auto const len = 8 + ((spread * spread) >> 9);         // 8..135
  std::string key(len, 'x');
  std::memcpy(key.data(), &k, sizeof(k));
  return key;
}

template <typename Key>
std::vector<Key> make_keys(std::uint64_t range, std::size_t n, std::uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::vector<Key> keys;
  keys.reserve(n);

  for (std::size_t i{}; i < n; ++i) {
    std::uint64_t const k = (rng() >> 2) | range;
    if constexpr (std::is_same_v<Key, std::string>) {
      keys.push_back(make_string_key(k));
    } else {
      keys.push_back(k);
    }
  }

  return keys;
}

} // namespace detail

// using AbslU64 = absl::flat_hash_map<std::uint64_t, std::size_t>;
// using AbslStr = absl::flat_hash_map<std::string, std::size_t>;

template <typename Map>
void BM_Build_Destroy(benchmark::State& state) {
  auto n = static_cast<std::size_t>(state.range(0));
  auto const present =
      detail::make_keys<typename Map::key_type>(detail::kPresentRange, n, detail::kPresentSeed);

  for (auto _ : state) {
    Map m;
    for (const auto& k : present) {
      m.try_emplace(k, 1);
    }
    benchmark::DoNotOptimize(m.size());
  }
}

template <typename Map>
void BM_Find(benchmark::State& state) {
  auto n = static_cast<std::size_t>(state.range(0));
  const auto present =
      detail::make_keys<typename Map::key_type>(detail::kPresentRange, n, detail::kPresentSeed);
  const auto absent =
      detail::make_keys<typename Map::key_type>(detail::kAbsentRange, n, detail::kAbsentSeed);

  Map m;
  for (const auto& k : present) {
    m.try_emplace(k, 1);
  }

  std::mt19937_64 rng(88);
  std::uniform_int_distribution<std::size_t> pick(0, n - 1);
  std::size_t hits = 0;
  constexpr std::size_t num_lookups = detail::per_iter;

  for (auto _ : state) {
    for (std::size_t i{}; i < num_lookups; ++i) {
      const auto at = pick(rng);
      const bool hit = rng() & 1;
      hits += m.count(hit ? present[at] : absent[at]);
    }
    benchmark::DoNotOptimize(hits);
  }
  state.SetItemsProcessed(state.iterations() * num_lookups);
}

template <typename Map>
void BM_Churn(benchmark::State& state) {
  auto n = static_cast<std::size_t>(state.range(0));
  auto present =
      detail::make_keys<typename Map::key_type>(detail::kPresentRange, n, detail::kPresentSeed);
  auto spare =
      detail::make_keys<typename Map::key_type>(detail::kSpareRange, n, detail::kSpareSeed);

  Map m;
  for (const auto& k : present) {
    m.try_emplace(k, 1);
  }

  std::mt19937_64 rng(67);
  std::uniform_int_distribution<std::size_t> pick(0, n - 1);
  std::size_t j{};
  constexpr std::size_t num_ops = detail::per_iter;

  for (auto _ : state) {
    for (std::size_t i{}; i < num_ops; ++i) {
      const auto at = pick(rng);
      m.erase(present[at]);
      m.try_emplace(spare[j], 1);
      std::swap(present[at], spare[j]);
      if (++j == n)
        j = 0;
    }
    benchmark::DoNotOptimize(m.size());
  }
  state.SetItemsProcessed(state.iterations() * num_ops);
}

template <typename Map>
void BM_Iterate(benchmark::State& state) {
  auto n = static_cast<std::size_t>(state.range(0));
  const auto present =
      detail::make_keys<typename Map::key_type>(detail::kPresentRange, n, detail::kPresentSeed);

  Map m;
  for (const auto& k : present) {
    m.try_emplace(k, 1);
  }

  typename Map::mapped_type sum{};
  const std::size_t num_passes = detail::per_iter / n + 1;

  for (auto _ : state) {
    for (std::size_t i{}; i < num_passes; ++i) {
      for (const auto& kv : m) {
        sum += kv.second;
      }
    }
    benchmark::DoNotOptimize(sum);
  }
  state.SetItemsProcessed(state.iterations() * num_passes * n);
}
// peak memory
