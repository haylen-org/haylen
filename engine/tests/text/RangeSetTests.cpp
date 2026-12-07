#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <random>
#include <string>
#include <tuple>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/RangeSet.hpp"

namespace haylen::text {

// Checks the chunked set against a plain list of ranges that maps each range one by one.
class RangeSetTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<RangeSet::Range> mapPlain(const std::vector<RangeSet::Range>& ranges, const ChangeSet& changes) {
        std::vector<RangeSet::Range> mapped;
        for (const RangeSet::Range& range : ranges) {
            const std::size_t from = changes.map(range.from, ChangeSet::Side::After);
            const std::size_t to = std::max(from, changes.map(range.to, ChangeSet::Side::Before));
            if (to > from || range.to == range.from) {
                mapped.push_back({.from = from, .to = to, .value = range.value});
            }
        }

        return mapped;
    }

    [[nodiscard]] static std::vector<RangeSet::Range> sorted(std::vector<RangeSet::Range> ranges) {
        std::ranges::sort(ranges, [](const RangeSet::Range& lhs, const RangeSet::Range& rhs) { return std::tie(lhs.from, lhs.to, lhs.value) < std::tie(rhs.from, rhs.to, rhs.value); });
        return ranges;
    }

    [[nodiscard]] static std::vector<RangeSet::Range> everything(const RangeSet& set, std::size_t length) {
        std::vector<RangeSet::Range> found;
        set.findStarting(0, length + 1, found);
        return found;
    }

    std::mt19937 random{11};
};

TEST_F(RangeSetTest, FollowsRandomEditsLikeAPlainList) {
    std::size_t length = 20000;
    RangeSet set;
    std::vector<RangeSet::Range> plain;
    std::uniform_int_distribution<std::size_t> place(0, length);
    for (std::uint32_t index = 0; index < 2000; ++index) {
        const std::size_t from = place(random);
        const RangeSet::Range range{.from = from, .to = std::min(length, from + index % 40), .value = index};
        set.add(range);
        plain.push_back(range);
    }

    for (int edit = 0; edit < 200; ++edit) {
        std::uniform_int_distribution<std::size_t> at(0, length);
        const std::size_t from = at(random);
        const std::size_t to = std::min(length, from + static_cast<std::size_t>(edit % 5) * 7);
        const ChangeSet changes(length, {{.from = from, .to = to, .text = std::string(static_cast<std::size_t>(edit % 3) * 4, 'x')}});
        set.map(changes);
        plain = mapPlain(plain, changes);
        length = changes.getNewLength();
        ASSERT_EQ(set.size(), plain.size());
    }

    EXPECT_EQ(sorted(everything(set, length)), sorted(plain));

    std::vector<RangeSet::Range> found;
    set.findOverlapping(5000, 5100, found);
    std::vector<RangeSet::Range> expected;
    for (const RangeSet::Range& range : plain) {
        if ((range.from < 5100 && range.to > 5000) || (range.from == range.to && range.from >= 5000 && range.from <= 5100)) {
            expected.push_back(range);
        }
    }

    EXPECT_EQ(sorted(found), sorted(expected));
}

TEST_F(RangeSetTest, ReplacesTheRangesThatStartInAnArea) {
    RangeSet set;
    set.add({.from = 0, .to = 3, .value = 1});
    set.add({.from = 4, .to = 9, .value = 2});
    set.add({.from = 10, .to = 12, .value = 3});
    const std::vector<RangeSet::Range> added{{.from = 4, .to = 5, .value = 7}, {.from = 6, .to = 8, .value = 8}};
    set.replace(4, 10, added);
    EXPECT_EQ(everything(set, 20), (std::vector<RangeSet::Range>{{.from = 0, .to = 3, .value = 1}, {.from = 4, .to = 5, .value = 7}, {.from = 6, .to = 8, .value = 8}, {.from = 10, .to = 12, .value = 3}}));
    const std::vector<RangeSet::Range> outside{{.from = 11, .to = 12, .value = 1}};
    EXPECT_THROW(set.replace(4, 10, outside), std::invalid_argument);
    EXPECT_THROW(set.add({.from = 3, .to = 1}), std::invalid_argument);
}

} // namespace haylen::text
