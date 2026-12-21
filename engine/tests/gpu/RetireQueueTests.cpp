#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "gpu/RetireQueue.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::gpu {

class RetireQueueTest : public testing::Test {
  protected:
    using Queue = RetireQueue<std::shared_ptr<int>>;

    static void releaseEntry(std::shared_ptr<int>& entry) {
        entry.reset();
    }
};

// An object that the first frame lets go of lives until the GPU finished that frame, while the count of finished frames is 0.
TEST_F(RetireQueueTest, KeepsWhatAFrameRetiresUntilThatFrameFinishes) {
    Queue queue;
    auto object = std::make_shared<int>(1);
    const std::weak_ptr<int> watched = object;
    queue.hold().keep();
    queue.retire(std::move(object), 1);

    queue.release(0, &RetireQueueTest::releaseEntry);
    EXPECT_FALSE(watched.expired());

    queue.release(1, &RetireQueueTest::releaseEntry);
    EXPECT_TRUE(watched.expired());
    EXPECT_EQ(queue.size(), 0U);
}

// The device holds the room of every object it made, so the destroys that retire those objects allocate nothing.
TEST_F(RetireQueueTest, RetiresTheObjectsItHoldsRoomForWithoutAllocating) {
    Queue queue;
    std::vector<std::shared_ptr<int>> objects;
    for (int object = 0; object < 64; ++object) {
        queue.hold().keep();
        objects.push_back(std::make_shared<int>(object));
    }

    const test::AllocationTracker tracker;
    for (std::shared_ptr<int>& object : objects) {
        queue.retire(std::move(object), 1);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::gpu
