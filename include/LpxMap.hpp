#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>

// metadata ctrl bytes
inline constexpr std::uint8_t k_empty = 0b1000'0000;
inline constexpr std::uint8_t k_tombstone = 0b1100'0000;
// k_occupied = 0b0xxxxxxx, xxxxxxx = 7 lowest bits of hash (h2)
inline constexpr std::uint8_t k_vacant_mask = 0x80;

template <typename M, typename K, typename V>
concept LpxMap = requires(M m, const M& cm, const K& k, const typename M::value_type& entry) {
  requires std::same_as<typename M::key_type, K>;
  requires std::same_as<typename M::mapped_type, V>;

  { m.insert(entry) } -> std::same_as<std::pair<typename M::iterator, bool>>;
  { m.find(k) } -> std::same_as<typename M::iterator>;
  { cm.find(k) } -> std::same_as<typename M::const_iterator>;
  { m.erase(k) } -> std::same_as<typename M::size_type>;
};

template <typename K, typename V>
struct Entry {
  K key;
  V value;

  template <typename KeyType, typename ValueType>
  Entry(KeyType&& k, ValueType&& v)
      : key{std::forward<KeyType>(k)}, value{std::forward<ValueType>(v)} {}
};

template <typename M, bool Const>
class EntryIterator {
  using K = M::key_type;
  using V = M::mapped_type;
  using TablePtr = std::conditional_t<Const, const M*, M*>;
  using ValRef = std::conditional_t<Const, const V&, V&>;

public:
  using reference = std::pair<const K&, ValRef>;
  using value_type = M::value_type;
  using difference_type = std::ptrdiff_t;
  using iterator_category = std::input_iterator_tag; // Todo: consider making this forward iterator

  struct ArrowProxy {
    reference ref;
    reference* operator->() { return &ref; }
  };
  using pointer = ArrowProxy;
  using size_type = M::size_type;

  EntryIterator() = default;
  EntryIterator(TablePtr t, size_type i) : t_{t}, i_{i} { skip(); }
  // iterator to const_iterator conversion
  template <bool C = Const>
    requires C
  EntryIterator(const EntryIterator<M, false>& other) : t_{other.t_}, i_{other.i_} {}

  reference operator*() const {
    auto& e = t_->slots_[i_];
    return {e.key, e.value};
  }
  ArrowProxy operator->() const { return {**this}; }

  EntryIterator& operator++() {
    ++i_;
    skip();
    return *this;
  }
  EntryIterator operator++(int) {
    auto c = *this;
    ++*this;
    return c;
  }

  friend bool operator==(const EntryIterator&, const EntryIterator&) = default;

private:
  friend class EntryIterator<M, !Const>;

  TablePtr t_ = nullptr;
  size_type i_ = 0;

  void skip() {
    while (i_ < t_->capacity_ && (t_->ctrl_[i_] & k_vacant_mask)) {
      ++i_;
    }
  }
};

template <typename K>
std::size_t hash_key(K key) {
  return std::hash<K>{}(key);
}

struct SplitHash {
  std::size_t h1;  // upper 57 bits
  std::uint8_t h2; // lower 7 bits
};

inline constexpr SplitHash split_hash(std::size_t hash) noexcept {
  return {hash >> 7, static_cast<uint8_t>(hash & 0x7F)};
}

// using fixed capacity for the maps
inline constexpr std::size_t k_cap_sm = 1 << 14;
inline constexpr std::size_t k_cap_md = 1 << 20;
inline constexpr std::size_t k_cap_lg = 1 << 24;