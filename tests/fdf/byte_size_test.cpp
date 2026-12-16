// SPDX-License-Identifier: Apache-2.0
// Provenance: created by locally executed LLMs, instructed and orchestrated by
// Ulrich Eisenecker.
/**
 * @file byte_size_test.cpp
 * @brief Tests for the byte-count parser the tools' tunables go through.
 */
#include <fdf/byte_size.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string_view>

TEST_CASE("plain and suffixed sizes parse")
{
   CHECK(fdf::parse_byte_size("512") == 512);
   CHECK(fdf::parse_byte_size("0") == 0);
   CHECK(fdf::parse_byte_size("512K") == 512 * 1024);
   CHECK(fdf::parse_byte_size("512k") == 512 * 1024);
   CHECK(fdf::parse_byte_size("4M") == 4 * 1024 * 1024);
   CHECK(fdf::parse_byte_size("2G") == 2ULL * 1024 * 1024 * 1024);
   CHECK(fdf::parse_byte_size("1m") == 1024 * 1024);
}

TEST_CASE("malformed sizes are refused rather than quietly read as zero")
{
   // A mistyped size that became 0 would turn a tuning run into a full re-read
   // of the tree — and the owner would not be told, which is the whole reason
   // this is a refusal and not a default.
   CHECK_FALSE(fdf::parse_byte_size("").has_value());
   CHECK_FALSE(fdf::parse_byte_size("K").has_value());
   CHECK_FALSE(fdf::parse_byte_size("abc").has_value());
   CHECK_FALSE(fdf::parse_byte_size("512X").has_value());
   CHECK_FALSE(fdf::parse_byte_size("512K extra").has_value());
   CHECK_FALSE(fdf::parse_byte_size("-1").has_value());
   CHECK_FALSE(fdf::parse_byte_size("1.5M").has_value());
   CHECK_FALSE(fdf::parse_byte_size("99999999999999999999G").has_value());
}
