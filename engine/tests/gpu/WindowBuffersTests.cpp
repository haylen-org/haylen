#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "gpu/WindowBuffers.hpp"
#include "haylen/gpu/WindowTransactions.hpp"

namespace haylen::gpu {

class WindowBuffersTest : public testing::Test {
  protected:
    // A window that takes every frame and tells it committed one when the test says so.
    class Window final : public WindowTransactions {
      public:
        [[nodiscard]] bool isAvailable() const override {
            return true;
        }

        void listen(Listener* value) noexcept override {
            listener = value;
        }

        [[nodiscard]] bool isCommitted() const noexcept override {
            return committed;
        }

        void present(const Frame&) override {}

        [[nodiscard]] bool preparePlainPresent() override {
            return committed;
        }

        Listener* listener = nullptr;
        bool committed = true;
    };

    void SetUp() override {
        closed.clear();
    }

    static void closeFence(int fence) noexcept {
        if (fence >= 0) {
            closed.push_back(fence);
        }
    }

    static inline std::vector<int> closed;
    Window window;
};

// The window hands a buffer back with the fence that the next frame waits for, which the caller takes once.
TEST_F(WindowBuffersTest, HandsOutTheBuffersThatTheWindowLetGoOfWithTheirFences) {
    WindowBuffers buffers(window, &WindowBuffersTest::closeFence);
    buffers.start();

    std::uint32_t index = 0;
    for (std::uint32_t expected = 0; expected < WindowBuffers::kCount; ++expected) {
        ASSERT_TRUE(buffers.acquire(0, index));
        EXPECT_EQ(index, expected);
    }

    EXPECT_FALSE(buffers.acquire(0, index));

    ASSERT_NE(window.listener, nullptr);
    window.listener->released(buffers.getId(1), 7);
    ASSERT_TRUE(buffers.acquire(0, index));
    EXPECT_EQ(index, 1U);
    EXPECT_EQ(buffers.takeFence(index), 7);
    EXPECT_EQ(buffers.takeFence(index), -1);
}

// A buffer that a new size replaced frees none of the buffers of the new size, and its fence is closed.
TEST_F(WindowBuffersTest, ClosesTheFenceOfABufferOfAnEarlierGeneration) {
    WindowBuffers buffers(window, &WindowBuffersTest::closeFence);
    buffers.start();

    std::uint32_t index = 0;
    ASSERT_TRUE(buffers.acquire(0, index));
    const std::uint32_t earlier = buffers.getId(index);

    buffers.end();
    buffers.start();
    for (std::uint32_t taken = 0; taken < WindowBuffers::kCount; ++taken) {
        ASSERT_TRUE(buffers.acquire(0, index));
    }

    window.listener->released(earlier, 9);
    EXPECT_FALSE(buffers.acquire(0, index));
    EXPECT_EQ(closed, std::vector<int>{9});
}

// A window that has not shown the frame before takes no other one until it tells that it did.
TEST_F(WindowBuffersTest, WaitsUntilTheWindowShowedTheFrameBefore) {
    WindowBuffers buffers(window, &WindowBuffersTest::closeFence);
    buffers.start();
    window.committed = false;

    std::uint32_t index = 0;
    EXPECT_FALSE(buffers.acquire(0, index));

    window.committed = true;
    window.listener->committed();
    EXPECT_TRUE(buffers.acquire(0, index));
}

// The buffers of a window that ended free nothing until they start again, and their fences close.
TEST_F(WindowBuffersTest, TakesNoBufferWhileTheBuffersAreEnded) {
    WindowBuffers buffers(window, &WindowBuffersTest::closeFence);
    buffers.start();

    std::uint32_t index = 0;
    ASSERT_TRUE(buffers.acquire(0, index));
    window.listener->released(buffers.getId(index), 4);
    buffers.end();

    EXPECT_FALSE(buffers.acquire(0, index));
    EXPECT_EQ(closed, std::vector<int>{4});
}

} // namespace haylen::gpu
