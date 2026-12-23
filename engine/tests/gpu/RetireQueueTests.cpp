#include <gtest/gtest.h>

#include <memory>

#include "gpu/RetireQueue.hpp"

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

} // namespace haylen::gpu
