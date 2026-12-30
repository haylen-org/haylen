#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <random>
#include <ratio>
#include <span>
#include <vector>

#include "gpu/metal/DrawableBacklog.hpp"

namespace haylen::gpu::metal {

// An iPhone at 60 refreshes a second with a layer of three drawables, by the times that one was measured with: the display link asks for a frame a little before each refresh, a frame that is due while the thread works starts as the thread ends, a frame waits for its drawable until the image three before it left the screen, and an image shows at the first free refresh that comes a while after the GPU finished it.
class DrawableBacklogTest : public testing::Test {
  protected:
    using Milliseconds = std::chrono::duration<double, std::milli>;

    // The time that the thread works in the frame of a refresh before the frame asks for its drawable.
    using Work = std::function<Milliseconds(int refresh)>;

    struct Screen {
        Milliseconds gpu;
        Milliseconds lead;
    };

    struct Played {
        int pictures = 0;
        int leftOut = 0;
        // The age of the input of each frame as its picture shows.
        std::vector<Milliseconds> ages;
    };

    static Played play(int refreshes, const Work& work, Screen screen, bool withRule) {
        DrawableBacklog backlog;
        Played played;
        std::vector<int> shown;
        Milliseconds end{-10.0};
        Milliseconds drawn{0.0};
        Milliseconds last{-kRefresh};
        for (int refresh = 0; refresh < refreshes; ++refresh) {
            const Milliseconds start = std::max(refresh * kRefresh - kLinkLead, end);
            refresh = std::max(refresh, static_cast<int>((start + kLinkLead) / kRefresh));
            if (withRule && backlog.leaveOut()) {
                ++played.leftOut;
                continue;
            }

            const Milliseconds asked = start + work(refresh);
            const Milliseconds given = shown.size() < 2 ? asked : shown[shown.size() - 2] * kRefresh;
            const Milliseconds got = std::max(asked, given);
            backlog.count(toDuration(got - asked), toDuration(start - end), toDuration(got - last), drawn <= got);
            last = got;

            end = got + kCommit;
            drawn = std::max(drawn, end) + screen.gpu;
            const int ready = static_cast<int>(std::ceil((drawn + screen.lead) / kRefresh));
            shown.push_back(shown.empty() ? ready : std::max(ready, shown.back() + 1));
            played.ages.push_back(shown.back() * kRefresh - start);
        }

        played.pictures = static_cast<int>(std::ranges::count_if(shown, [refreshes](int refresh) { return refresh < refreshes; }));
        return played;
    }

    static std::ptrdiff_t countOld(const Played& played) {
        return std::ranges::count_if(played.ages, [](Milliseconds age) { return age > kOld; });
    }

    static DrawableBacklog::Duration toDuration(Milliseconds value) {
        return std::chrono::duration_cast<DrawableBacklog::Duration>(value);
    }

    // A work around a mean, the same at every play of one seed.
    static Work swing(double mean, double by, unsigned seed) {
        std::mt19937 random(seed);
        std::vector<Milliseconds> works(kRefreshes);
        for (Milliseconds& work : works) {
            const double share = static_cast<double>(random()) / static_cast<double>(std::mt19937::max());
            work = Milliseconds(std::max(0.5, mean + (share * 2.0 - 1.0) * by));
        }

        return [works](int refresh) { return works[static_cast<std::size_t>(std::min(refresh, kRefreshes - 1))]; };
    }

    static constexpr Milliseconds kRefresh{1000.0 / 60.0};
    static constexpr Milliseconds kLinkLead{3.8};
    static constexpr Milliseconds kCommit{1.0};
    static constexpr Screen kPhone{.gpu = Milliseconds(3.0), .lead = Milliseconds(15.0)};
    static constexpr int kRefreshes = 600;

    // The input of a frame on time is 37 ms old as it shows, and 49 ms in the state after a late frame.
    static constexpr Milliseconds kOld{43.0};
};

// One late frame, two in a row, one of several refreshes and a late frame every second each cost one refresh without a frame, and the input is as young as before a few frames later. Without the rule one late frame keeps the input of every later one old.
TEST_F(DrawableBacklogTest, KeepsTheInputYoungAfterEachLateFrame) {
    const std::map<int, Milliseconds> late{{100, Milliseconds(21)}, {200, Milliseconds(21)}, {201, Milliseconds(21)}, {300, Milliseconds(41)}, {360, Milliseconds(21)}, {420, Milliseconds(21)}, {480, Milliseconds(21)}};
    // clang-format off
    const auto work = [&late](int refresh) {
        const auto found = late.find(refresh);
        return found == late.end() ? Milliseconds(3.0) : found->second;
    };
    // clang-format on
    const Played without = play(kRefreshes, work, kPhone, false);
    const Played with = play(kRefreshes, work, kPhone, true);
    EXPECT_GT(countOld(without), kRefreshes / 2);
    EXPECT_LE(countOld(with), 6 * 6);
    EXPECT_EQ(with.leftOut, 6);
}

// Late frames close together, such as the first ones of a scene, each take the help of the one left out before them, and the input is young again half a second after the last of them.
TEST_F(DrawableBacklogTest, KeepsTheInputYoungAfterABurstOfLateFrames) {
    // clang-format off
    const Work work = [](int refresh) { return Milliseconds(refresh >= 100 && refresh <= 220 && refresh % 30 == 10 ? 21 : 3); };
    // clang-format on
    const Played played = play(kRefreshes, work, kPhone, true);
    const std::span<const Milliseconds> rest = std::span(played.ages).subspan(250);
    EXPECT_TRUE(std::ranges::all_of(rest, [](Milliseconds age) { return age < kOld; }));
    EXPECT_LE(played.leftOut, 5);
}

// A thread that is free for most of the time and still finds every drawable taken, for a reason that no frame left out ends, loses no more than one picture in a hundred over a long time.
TEST_F(DrawableBacklogTest, KeepsThePicturesOfAFreeThreadThatStaysBehind) {
    DrawableBacklog backlog;
    int leftOut = 0;
    for (int frame = 0; frame < 10 * kRefreshes; ++frame) {
        leftOut += backlog.leaveOut() ? 1 : 0;
        backlog.count(std::chrono::milliseconds(12), std::chrono::milliseconds(1), std::chrono::milliseconds(17), true);
    }

    EXPECT_GT(leftOut, 0);
    EXPECT_LE(leftOut, 10 * kRefreshes / 100);
}

// An app whose work on the processor takes about a whole refresh falls behind by itself, so a frame left out buys it nothing. It keeps its pictures, whatever its work, its GPU and the lead of the display, all but about one in a hundred.
TEST_F(DrawableBacklogTest, KeepsThePicturesOfAnAppWhoseProcessorIsBusy) {
    std::vector<Work> works;
    for (const double steady : {9.0, 11.0, 13.0, 14.0, 15.0, 16.0, 16.5, 18.0, 20.0, 30.0}) {
        works.emplace_back([steady](int) { return Milliseconds(steady); });
    }

    for (const double mean : {9.0, 11.0, 13.0, 15.0}) {
        for (const double by : {3.0, 6.0}) {
            for (const unsigned seed : {1U, 2U, 3U}) {
                works.push_back(swing(mean, by, seed));
            }
        }
    }

    int leftOut = 0;
    for (std::size_t index = 0; index < works.size(); ++index) {
        for (const double gpu : {3.0, 6.0, 9.0}) {
            for (const double lead : {13.0, 15.0, 18.0}) {
                SCOPED_TRACE(testing::Message() << "work " << index << ", GPU " << gpu << " ms, lead " << lead << " ms");
                const Screen screen{.gpu = Milliseconds(gpu), .lead = Milliseconds(lead)};
                const Played without = play(kRefreshes, works[index], screen, false);
                const Played with = play(kRefreshes, works[index], screen, true);
                EXPECT_GE(with.pictures, without.pictures - kRefreshes / 100);
                leftOut += with.leftOut;
            }
        }
    }

    EXPECT_GT(leftOut, 0);
}

// A GPU that still draws the frames before it holds the drawables as well, and a refresh without a frame would win nothing.
TEST_F(DrawableBacklogTest, LeavesOutNoFrameWhileTheGpuIsWhatIsSlow) {
    DrawableBacklog backlog;
    for (int frame = 0; frame < kRefreshes; ++frame) {
        backlog.count(std::chrono::milliseconds(12), std::chrono::milliseconds(1), std::chrono::milliseconds(17), false);
        ASSERT_FALSE(backlog.leaveOut());
    }
}

// An app that draws only what changed starts frames that present nothing. Such a frame neither ends the late state, nor uses up a frame left out, nor shortens the pause until the next one.
TEST_F(DrawableBacklogTest, CountsOnlyTheFramesThatPresent) {
    DrawableBacklog backlog;
    // clang-format off
    const auto startEmptyFrames = [&backlog](int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            ASSERT_FALSE(backlog.leaveOut());
        }
    };
    const auto presentLateFrames = [&backlog](int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            backlog.count(std::chrono::milliseconds(4), std::chrono::milliseconds(1), std::chrono::milliseconds(17), true);
        }
    };
    // clang-format on

    presentLateFrames(DrawableBacklog::kFrames - 1);
    startEmptyFrames(kRefreshes);
    presentLateFrames(1);
    ASSERT_TRUE(backlog.leaveOut());
    startEmptyFrames(kRefreshes);

    // The frames came late again at once, so the one left out did not help, and only frames that present pass the pause that follows it.
    presentLateFrames(DrawableBacklog::kFrames);
    ASSERT_TRUE(backlog.leaveOut());
    startEmptyFrames(DrawableBacklog::kLongestPause);
    presentLateFrames(DrawableBacklog::kFrames);
    startEmptyFrames(kRefreshes);
    presentLateFrames(DrawableBacklog::kLongestPause);
    EXPECT_TRUE(backlog.leaveOut());
}

} // namespace haylen::gpu::metal
