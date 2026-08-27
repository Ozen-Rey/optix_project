#include <catch2/catch_test_macros.hpp>

#include "rtco/core/bitmask.hpp"

using namespace rtco;

TEST_CASE("bitmask set and clear") {
  auto mask = set_bit(0U, 3U);
  REQUIRE(is_set(mask, 3U));
  mask = clear_bit(mask, 3U);
  REQUIRE_FALSE(is_set(mask, 3U));
}

TEST_CASE("bitmask count full all first") {
  REQUIRE(count_bits(0b1011U) == 3U);
  REQUIRE(full_mask(1U) == 0x1U);
  REQUIRE(full_mask(4U) == 0xFU);
  REQUIRE(full_mask(31U) == 0x7FFF'FFFFU);
  REQUIRE(full_mask(32U) == 0xFFFF'FFFFU);
  REQUIRE(all_set(0xFU, 4U));
  REQUIRE_FALSE(all_set(0x7U, 4U));
  REQUIRE(first_set(0U) == -1);
  REQUIRE(first_set(0b1000U) == 3);
}

TEST_CASE("bitmask search support limit") {
  REQUIRE(RTCO_MAX_BITMASK_NODES == 32U);
  REQUIRE(supports_bitmask_search(32U));
  REQUIRE_FALSE(supports_bitmask_search(33U));
}
