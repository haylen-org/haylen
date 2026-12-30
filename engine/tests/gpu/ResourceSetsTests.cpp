#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "gpu/ResourceSets.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::gpu {

class ResourceSetsTest : public testing::Test {
  protected:
    using Sets = ResourceSets<int>;

    [[nodiscard]] static Sets::Key makeKey(std::uint64_t buffer, std::uint64_t image, std::uint64_t sampler) {
        Sets::Key key{.layout = 7};
        key.buffers[0] = buffer;
        key.images[1] = image;
        key.samplers[1] = sampler;
        return key;
    }

    [[nodiscard]] std::vector<int> collect() {
        std::vector<int> released;
        sets.collect([&released](int set) { released.push_back(set); });
        std::ranges::sort(released);
        return released;
    }

    Sets sets;
};

// The resources of a scene that ends go in one frame, and one pass over the sets lets go of every set that held one of them, while the ids of buffers, images and samplers count apart.
TEST_F(ResourceSetsTest, LetsGoOfTheSetsOfEveryResourceThatWentAtOnce) {
    sets.add(makeKey(1, 2, 3), 10, 1);
    sets.add(makeKey(4, 5, 3), 11, 1);
    sets.add(makeKey(2, 1, 4), 12, 1);
    sets.add(makeKey(9, 9, 9), 13, 1);
    EXPECT_EQ(collect(), std::vector<int>{});

    sets.forget(Sets::Kind::Buffer, 4);
    sets.forget(Sets::Kind::Image, 2);
    sets.forget(Sets::Kind::Sampler, 1);
    EXPECT_EQ(collect(), (std::vector<int>{10, 11}));
    EXPECT_EQ(sets.size(), 2U);
    EXPECT_EQ(sets.find(makeKey(1, 2, 3), 2), nullptr);
    ASSERT_NE(sets.find(makeKey(2, 1, 4), 2), nullptr);
    EXPECT_EQ(collect(), std::vector<int>{});
}

// The end of a scene marks thousands of resources, which allocates nothing, and one that no set holds starts no pass.
TEST_F(ResourceSetsTest, MarksAResourceThatWentWithoutAllocating) {
    sets.add(makeKey(1, 2, 3), 10, 1);
    sets.add(makeKey(1, 4, 3), 11, 1);

    const test::AllocationTracker tracker;
    for (std::uint64_t id = 1; id < 1000; ++id) {
        sets.forget(Sets::Kind::Buffer, id);
        sets.forget(Sets::Kind::Image, id);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(collect(), (std::vector<int>{10, 11}));
    sets.add(makeKey(5, 2, 3), 12, 2);
    EXPECT_EQ(collect(), std::vector<int>{});
}

TEST_F(ResourceSetsTest, FindsTheSetsOfAKeyAndLetsGoOfThoseThatNoFrameUsed) {
    Sets::Key levels = makeKey(1, 2, 3);
    levels.storageImages[0] = 8;
    sets.add(levels, 20, 1);
    levels.storageLevels[0] = 1;
    EXPECT_EQ(sets.find(levels, 5), nullptr);
    sets.add(levels, 21, 1);
    ASSERT_NE(sets.find(levels, 5), nullptr);
    EXPECT_EQ(*sets.find(levels, 5), 21);

    std::vector<int> released;
    sets.releaseUnused([](std::uint64_t used) { return used < 5; }, [&released](int set) { released.push_back(set); });
    EXPECT_EQ(released, std::vector<int>{20});
    EXPECT_EQ(sets.size(), 1U);
}

} // namespace haylen::gpu
