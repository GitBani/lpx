#include <gtest/gtest.h>
#include <random>
#include <unordered_map>

#include "LpxMap.hpp"
#include "ModTombMap.hpp"

template <LpxMap<int, int> M>
class CompareToStd : public testing::Test {};

using Maps = testing::Types<ModTombMap<int, int>>;
TYPED_TEST_SUITE(CompareToStd, Maps);

TYPED_TEST(CompareToStd, MatchStd) {
  TypeParam mine{k_cap_lg};
  std::unordered_map<int, int> reference;

  std::random_device rd;
  std::mt19937 rng(rd());

  for (int i = 0; i < 1'000'000; ++i) {
    int op = rng() % 3;
    // small key range gets collisions/duplicates
    int key = rng() % 200;
    int val = rng() % 1000;

    switch (op) {
    case 0: {
      typename TypeParam::value_type entry{key, val};

      auto [actual, actual_inserted] = mine.insert(entry);
      auto [expected, expected_inserted] = reference.insert(entry);

      ASSERT_EQ(actual_inserted, expected_inserted) << "insert mismatch at op " << i;
      ASSERT_EQ(actual->second, expected->second) << "insert mismatch at op " << i;
      break;
    }
    case 1: {
      // Mutable find.
      auto actual = mine.find(key);
      auto expected = reference.find(key);

      ASSERT_EQ(actual == mine.end(), expected == reference.end())
          << "mutable find mismatch at op " << i;

      if (expected != reference.end())
        ASSERT_EQ(actual->second, expected->second) << "mutable find mismatch at op " << i;

      // Const find.
      const TypeParam& const_mine = mine;
      const auto& const_reference = reference;

      auto const_actual = const_mine.find(key);
      auto const_expected = const_reference.find(key);

      ASSERT_EQ(const_actual == const_mine.end(), const_expected == const_reference.end())
          << "const find mismatch at op " << i;

      if (const_expected != const_reference.end())
        ASSERT_EQ(const_actual->second, const_expected->second)
            << "const find mismatch at op " << i;

      break;
    }
    case 2: {
      auto actual = mine.erase(key);
      auto expected = reference.erase(key);

      ASSERT_EQ(actual, expected) << "erase mismatch at op " << i;
      break;
    }
    }
  }
}
