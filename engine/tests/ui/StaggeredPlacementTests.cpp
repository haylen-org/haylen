#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include "support/AllocationTracker.hpp"
#include "ui/components/collections/SizeCache.hpp"
#include "ui/components/collections/StaggeredPlacement.hpp"

namespace haylen::ui {

class StaggeredPlacementTest : public ::testing::Test {
  protected:
    // Measures every item at its length before the placement arranges them in lanes 100 units wide.
    void place(const std::vector<float>& lengths, std::size_t lanes, const std::vector<std::uint16_t>& spans = {}) {
        fill(sizes, lengths);
        placement.arrange(makeInput(lengths.size(), lanes, spans));
    }

    // Places the items again in a placement of their own, which arranges every item from the start.
    void placeFresh(const std::vector<float>& lengths, std::size_t lanes, const std::vector<std::uint16_t>& spans = {}) {
        fill(freshSizes, lengths);
        fresh.arrange(makeInput(lengths.size(), lanes, spans));
    }

    void expectSamePlaces(std::size_t count) const {
        for (std::size_t index = 0; index < count; ++index) {
            EXPECT_DOUBLE_EQ(placement.getOffset(index), fresh.getOffset(index));
            EXPECT_FLOAT_EQ(placement.getSlot(index).crossStart, fresh.getSlot(index).crossStart);
        }
    }

    [[nodiscard]] static CollectionLayout::Input makeInput(std::size_t count, std::size_t lanes, const std::vector<std::uint16_t>& spans) {
        const float cross = kLaneLength * static_cast<float>(lanes) + kGap * static_cast<float>(lanes - 1);
        return {.count = count, .crossLength = cross, .gap = kGap, .lanes = lanes, .spans = spans};
    }

    static void fill(SizeCache& cache, const std::vector<float>& lengths) {
        cache.setEstimates(std::vector<float>{kEstimate}, kEstimate);
        cache.assign(std::vector<std::uint16_t>(lengths.size(), 0));
        for (std::size_t index = 0; index < lengths.size(); ++index) {
            cache.measure(index, lengths[index]);
        }
    }

    [[nodiscard]] std::size_t getLane(std::size_t index) const {
        return static_cast<std::size_t>(placement.getSlot(index).crossStart / (kLaneLength + kGap));
    }

    [[nodiscard]] bool takesWholeLine(std::size_t index) const {
        return placement.getSlot(index).crossLength > kLaneLength;
    }

    [[nodiscard]] double getEnd(std::size_t index) const {
        return placement.getOffset(index) + placement.getExtent(index);
    }

    [[nodiscard]] static std::vector<float> makeLengths(std::size_t count, unsigned seed) {
        std::mt19937 random(seed);
        std::uniform_real_distribution<float> length(20.0F, 300.0F);
        std::vector<float> lengths(count);
        for (float& value : lengths) {
            value = std::round(length(random));
        }

        return lengths;
    }

    static constexpr float kEstimate = 50.0F;
    static constexpr float kLaneLength = 100.0F;
    static constexpr float kGap = 10.0F;

    SizeCache sizes;
    StaggeredPlacement placement{sizes};
    SizeCache freshSizes;
    StaggeredPlacement fresh{freshSizes};
};

TEST_F(StaggeredPlacementTest, PlacesEachItemAtTheEndOfTheLaneThatEndsFirst) {
    place({100.0F, 50.0F, 80.0F, 30.0F, 60.0F}, 3);

    EXPECT_DOUBLE_EQ(placement.getOffset(0), 0.0);
    EXPECT_DOUBLE_EQ(placement.getOffset(1), 0.0);
    EXPECT_DOUBLE_EQ(placement.getOffset(2), 0.0);
    EXPECT_EQ(getLane(3), 1U);
    EXPECT_DOUBLE_EQ(placement.getOffset(3), 60.0);
    EXPECT_EQ(getLane(4), 2U);
    EXPECT_DOUBLE_EQ(placement.getOffset(4), 90.0);
    EXPECT_DOUBLE_EQ(placement.getTotal(), 150.0);

    const CollectionLayout::Slot slot = placement.getSlot(4);
    EXPECT_FLOAT_EQ(slot.crossStart, 220.0F);
    EXPECT_FLOAT_EQ(slot.crossLength, 100.0F);
    EXPECT_FLOAT_EQ(placement.getExtent(3), 30.0F);
}

TEST_F(StaggeredPlacementTest, PutsItemsThatSpanMoreThanOneLaneOnTheirOwnLine) {
    place({100.0F, 40.0F, 20.0F, 70.0F, 30.0F}, 2, {1, 1, 0, 1, 1});

    // The header starts below the longest lane, and the lanes start again together below it.
    EXPECT_TRUE(takesWholeLine(2));
    EXPECT_DOUBLE_EQ(placement.getOffset(2), 110.0);
    EXPECT_FLOAT_EQ(placement.getSlot(2).crossLength, 210.0F);
    EXPECT_DOUBLE_EQ(placement.getOffset(3), 140.0);
    EXPECT_DOUBLE_EQ(placement.getOffset(4), 140.0);
    EXPECT_EQ(getLane(3), 0U);
    EXPECT_EQ(getLane(4), 1U);
}

// Many items of random lengths fill every lane without a hole, start in their order, and stay within one item of the shortest lane.
TEST_F(StaggeredPlacementTest, FillsTheLanesWithoutHoles) {
    constexpr std::size_t kLanes = 4;
    const std::vector<float> lengths = makeLengths(10000, 11);
    place(lengths, kLanes);

    std::vector<double> laneEnds(kLanes, 0.0);
    for (std::size_t index = 0; index < lengths.size(); ++index) {
        const std::size_t lane = getLane(index);
        ASSERT_LT(lane, kLanes);
        EXPECT_DOUBLE_EQ(placement.getOffset(index), laneEnds[lane]);
        if (index > 0) {
            EXPECT_GE(placement.getOffset(index), placement.getOffset(index - 1));
        }

        laneEnds[lane] = getEnd(index) + kGap;
    }

    const auto [shortest, longest] = std::ranges::minmax_element(laneEnds);
    EXPECT_LE(*longest - *shortest, 300.0 + kGap);
    EXPECT_DOUBLE_EQ(placement.getTotal(), *longest - kGap);
}

// The range of a stretch holds every item that reaches into it from the first to the last one that do, and widening it adds the next item of every lane on both sides.
TEST_F(StaggeredPlacementTest, FindsTheItemsOfAStretchAndTheirNeighbors) {
    constexpr std::size_t kLanes = 3;
    const std::vector<float> lengths = makeLengths(3000, 5);
    std::vector<std::uint16_t> spans(lengths.size(), 1);
    for (std::size_t index = 40; index < spans.size(); index += 97) {
        spans[index] = 0;
    }

    place(lengths, kLanes, spans);

    std::mt19937 random(3);
    std::uniform_real_distribution<double> offset(0.0, placement.getTotal());
    for (int probe = 0; probe < 200; ++probe) {
        const double start = offset(random);
        const double end = start + 700.0;
        const CollectionPlacement::Range range = placement.findRange(start, end);
        for (std::size_t index = 0; index < lengths.size(); ++index) {
            const bool reaches = getEnd(index) > start && placement.getOffset(index) <= end;
            if (reaches) {
                EXPECT_GE(index, range.first);
                EXPECT_LE(index, range.last);
            }
        }

        EXPECT_GT(getEnd(range.first), start);
        EXPECT_LE(placement.getOffset(range.last), end);

        const CollectionPlacement::Range wide = placement.widen(range);
        for (std::size_t lane = 0; lane < kLanes; ++lane) {
            for (std::size_t index = range.last + 1; index < lengths.size(); ++index) {
                if (takesWholeLine(index) || getLane(index) == lane) {
                    EXPECT_LE(index, wide.last);
                    break;
                }
            }

            for (std::size_t index = range.first; index > 0; --index) {
                if (takesWholeLine(index - 1) || getLane(index - 1) == lane) {
                    EXPECT_GE(index - 1, wide.first);
                    break;
                }
            }
        }
    }
}

TEST_F(StaggeredPlacementTest, FindsTheItemUnderAPoint) {
    const std::vector<float> lengths = makeLengths(500, 9);
    place(lengths, 3);

    for (std::size_t index = 0; index < lengths.size(); index += 7) {
        const double offset = placement.getOffset(index) + placement.getExtent(index) / 2.0;
        const CollectionLayout::Slot slot = placement.getSlot(index);
        EXPECT_EQ(placement.findItemAt(offset, slot.crossStart + slot.crossLength / 2.0F), index);
    }

    // Past the end of a short lane the point takes the last item of that lane.
    const std::size_t last = lengths.size() - 1;
    EXPECT_EQ(getLane(placement.findItemAt(placement.getTotal() + 50.0, placement.getSlot(last).crossStart + 1.0F)), getLane(last));
}

TEST_F(StaggeredPlacementTest, ArrangesAgainFromTheFirstChangedItem) {
    const std::vector<float> lengths = makeLengths(400, 2);
    std::vector<std::uint16_t> spans(lengths.size(), 1);
    place(lengths, 3, spans);

    spans[150] = 0;
    placement.arrangeFrom(makeInput(lengths.size(), 3, spans), 150);
    placeFresh(lengths, 3, spans);
    expectSamePlaces(lengths.size());
}

// Lengths measured in a frame move the items after the first of them once it settles, and neither the queries nor settling allocate.
TEST_F(StaggeredPlacementTest, SettlesMeasuredLengthsWithoutAllocating) {
    std::vector<float> lengths = makeLengths(2000, 4);
    place(lengths, 3);

    const double before = placement.getOffset(100);
    lengths[500] += 40.0F;
    lengths[800] -= 10.0F;
    {
        const test::AllocationTracker tracker;
        placement.measure(500, lengths[500]);
        placement.measure(800, lengths[800]);
        placement.settle();

        const CollectionPlacement::Range range = placement.widen(placement.findRange(5000.0, 6000.0));
        static_cast<void>(placement.findItemAt(5500.0, 150.0F));
        static_cast<void>(placement.findPlace(5500.0));
        static_cast<void>(placement.findNextStart(5500.0));
        static_cast<void>(placement.findFirstFrom(5500.0, 1.0));
        EXPECT_LE(range.first, range.last);
        EXPECT_EQ(tracker.getAllocations(), 0U);
    }

    EXPECT_DOUBLE_EQ(placement.getOffset(100), before);
    placeFresh(lengths, 3);
    expectSamePlaces(lengths.size());
    EXPECT_DOUBLE_EQ(placement.getTotal(), fresh.getTotal());
}

} // namespace haylen::ui
