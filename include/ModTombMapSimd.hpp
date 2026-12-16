#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>

#include "LpxMap.hpp"

template <typename K, typename V>
class ModTombMapSimd {
public:
  using key_type = K;
  using mapped_type = V;
  using value_type = std::pair<const K, V>;
  using size_type = std::size_t;
  using iterator = EntryIterator<ModTombMapSimd, false>;
  using const_iterator = EntryIterator<ModTombMapSimd, true>;

  iterator begin() { return {this, 0}; }
  iterator end() { return {this, capacity_}; }
  const_iterator begin() const { return {this, 0}; }
  const_iterator end() const { return {this, capacity_}; }

  explicit ModTombMapSimd(size_type capacity)
      : capacity_{capacity}, ctrl_{std::make_unique_for_overwrite<std::uint8_t[]>(capacity)},
        slots_{entry_allocator.allocate(capacity)} {
    std::fill_n(ctrl_.get(), capacity, k_empty);
  }

  ~ModTombMapSimd() {
    for (size_type i{0}; i < capacity_; ++i) {
      if (!(ctrl_[i] & k_vacant_mask)) {
        std::destroy_at(&slots_[i]);
      }
    }
    entry_allocator.deallocate(slots_, capacity_);
  }

  ModTombMapSimd(const ModTombMapSimd& other) = delete;
  ModTombMapSimd& operator=(const ModTombMapSimd& other) = delete;
  ModTombMapSimd(ModTombMapSimd&& other) = delete;
  ModTombMapSimd& operator=(ModTombMapSimd&& other) = delete;

  std::pair<iterator, bool> insert(const value_type& entry) {
    auto& [key, value] = entry;
    auto [h1, h2] = split_hash(hash_key(key));
    auto i = h1 % capacity_;
    std::optional<std::size_t> tombstone_idx;

    for (;; ++i) {
      if (i == capacity_)
        i = 0;
      if (ctrl_[i] == k_empty) {
        i = tombstone_idx.value_or(i);
        std::construct_at(&slots_[i], key, value);
        ctrl_[i] = h2;
        ++size_;
        return {iterator{this, i}, true};
      }
      if (ctrl_[i] == k_tombstone && !tombstone_idx) {
        // take note of available tombstone, keep probing
        // to check if this is duplicate insert
        tombstone_idx = i;
        continue;
      }
      if (ctrl_[i] == h2 && slots_[i].key == key) {
        return {iterator{this, i}, false};
      }
    }

    // unreachable (resizing needs to implemented first)
    return {iterator{this, i}, false};
  }

  size_type erase(const key_type& key) {
    auto i = find_idx(key);
    if (i == capacity_)
      return 0;
    ctrl_[i] = k_tombstone;
    std::destroy_at(&slots_[i]);
    --size_;
    return 1;
  }

  [[nodiscard]] iterator find(const key_type& key) {
    auto i = find_idx(key);
    if (i == capacity_)
      return end();
    return iterator{this, i};
  }

  [[nodiscard]] const_iterator find(const key_type& key) const {
    auto i = find_idx(key);
    if (i == capacity_)
      return end();
    return const_iterator{this, i};
  }

  size_type size() const { return size_; }

private:
  template <typename, bool>
  friend class EntryIterator;

  size_type size_{0};
  size_type capacity_;
  std::unique_ptr<std::uint8_t[]> ctrl_;
  std::allocator<Entry<K, V>> entry_allocator{};
  Entry<K, V>* slots_;

  [[nodiscard]] size_type find_idx(const key_type& key) const {
    auto [h1, h2] = split_hash(hash_key(key));
    auto i = h1 % capacity_;

    for (;; ++i) {
      if (i == capacity_)
        i = 0;
      if (ctrl_[i] == h2 && slots_[i].key == key) {
        return i;
      }
      if (ctrl_[i] == k_empty) {
        return capacity_;
      }
    }

    // unreachable (resizing needs to implemented first)
    return capacity_;
  }

  // Todo: move to free function that works on all of my maps
  friend std::ostream& operator<<(std::ostream& os, const ModTombMapSimd& map) {
    os << '{';
    size_type i{0};
    size_type counter{0};
    for (; counter < map.size_ && i < map.capacity_; ++i) {
      if (!(map.ctrl_[i] & k_vacant_mask)) {
        os << map.slots_[i].key << ": " << map.slots_[i].value;
        ++counter;
        break;
      }
    }
    for (++i; counter < map.size_ && i < map.capacity_; ++i) {
      if (!(map.ctrl_[i] & k_vacant_mask)) {
        os << ", " << map.slots_[i].key << ": " << map.slots_[i].value;
        ++counter;
      }
    }
    os << "} (Size: " << map.size_ << ")\n";
    return os;
  }
};
