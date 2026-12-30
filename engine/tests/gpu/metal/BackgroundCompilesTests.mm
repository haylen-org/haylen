#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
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
    std::vector<int> attempts;
    std::map<int, std::function<void(BackgroundCompiles::Outcome)>> running;
    std::shared_ptr<BackgroundCompiles> compiles = std::make_shared<BackgroundCompiles>(kAtOnce);

    void start(int number) {
        // clang-format off
        compiles->start(static_cast<std::uint64_t>(number), [this, number](int attempt, std::function<void(BackgroundCompiles::Outcome)> ended) {
            started.push_back(number);
            attempts.push_back(attempt);
            running.emplace(number, std::move(ended));
        });
        // clang-format on
    }

    void end(int number, BackgroundCompiles::Outcome outcome = BackgroundCompiles::Outcome::Done) {
        const std::function<void(BackgroundCompiles::Outcome)> ended = running.at(number);
        running.erase(number);
        ended(outcome);
    }
};

// A device with little memory compiles one pipeline at a time, and every other one no more than the service of its system runs at once, so no compile of a frame waits behind them.
TEST_F(BackgroundCompilesTest, RunsNoMoreThanTheServiceHasPlaces) {
    static constexpr std::uint64_t kGigabyte = 1ULL << 30U;
    EXPECT_EQ(BackgroundCompiles::countAtOnce(2 * kGigabyte, 14), 1U);
    EXPECT_EQ(BackgroundCompiles::countAtOnce(3 * kGigabyte, 1), 1U);
    EXPECT_EQ(BackgroundCompiles::countAtOnce(3 * kGigabyte, 2), 2U);
    EXPECT_EQ(BackgroundCompiles::countAtOnce(3 * kGigabyte, 3), 3U);
    EXPECT_EQ(BackgroundCompiles::countAtOnce(16 * kGigabyte, 14), 4U);
}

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
    end(first + 1, BackgroundCompiles::Outcome::Again);
    EXPECT_EQ(started.back(), first + 1);
    EXPECT_EQ(attempts.back(), 1);
}

// The service of the system that fails once makes the pipeline when it is asked again, behind the others that wait, and one that fails every time is asked no more than a few times.
TEST_F(BackgroundCompilesTest, RunsACompileThatFailedAgainBehindTheOthersAFewTimes) {
    using Outcome = BackgroundCompiles::Outcome;
    const int last = static_cast<int>(kAtOnce) + 1;
    for (int number = 1; number <= last; ++number) {
        start(number);
    }

    end(1, Outcome::Again);
    EXPECT_EQ(started.back(), last);
    end(2);
    EXPECT_EQ(started.back(), 1);
    EXPECT_EQ(attempts.back(), 2);
    end(1, Outcome::Again);
    EXPECT_EQ(attempts.back(), BackgroundCompiles::kMostAttempts);

    const std::size_t count = started.size();
    end(1, Outcome::Again);
    end(last);
    EXPECT_EQ(started.size(), count);
    EXPECT_TRUE(running.empty());
}

} // namespace haylen::gpu::metal
