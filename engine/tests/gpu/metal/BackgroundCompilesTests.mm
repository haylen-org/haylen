#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "gpu/metal/BackgroundCompiles.hpp"

namespace haylen::gpu::metal {

class BackgroundCompilesTest : public testing::Test {
  protected:
    static constexpr std::size_t kAtOnce = 2;

    // The numbers of the compiles that started, in their order, and what ends each one that runs.
    std::vector<int> started;
    std::map<int, std::function<void()>> running;
    std::shared_ptr<BackgroundCompiles> compiles = std::make_shared<BackgroundCompiles>(kAtOnce);

    void start(int number) {
        // clang-format off
        compiles->start(static_cast<std::uint64_t>(number), [this, number](std::function<void()> ended) {
            started.push_back(number);
            running.emplace(number, std::move(ended));
        });
        // clang-format on
    }

    void end(int number) {
        const std::function<void()> ended = running.at(number);
        running.erase(number);
        ended();
    }
};

TEST_F(BackgroundCompilesTest, RunsAFewAtATimeAndTheOthersInTheirOrder) {
    const int count = static_cast<int>(kAtOnce) + 4;
    for (int number = 1; number <= count; ++number) {
        start(number);
    }

    EXPECT_EQ(started.size(), kAtOnce);
    for (int number = 1; number <= count; ++number) {
        ASSERT_TRUE(running.contains(number));
        end(number);
        EXPECT_LE(running.size(), kAtOnce);
    }

    EXPECT_EQ(started.size(), static_cast<std::size_t>(count));
    EXPECT_TRUE(std::ranges::is_sorted(started));
}

// A pipeline that goes before its compile started, and a device that ends, leave the service of the system nothing to do for them.
TEST_F(BackgroundCompilesTest, NeverStartsWhatWasDroppedOrStillWaitedAtTheClose) {
    const int first = static_cast<int>(kAtOnce) + 1;
    for (int number = 1; number <= first + 2; ++number) {
        start(number);
    }

    compiles->drop(static_cast<std::uint64_t>(first));
    end(1);
    EXPECT_EQ(started.back(), first + 1);

    compiles->close();
    end(first + 1);
    EXPECT_EQ(started.back(), first + 1);
}

} // namespace haylen::gpu::metal
