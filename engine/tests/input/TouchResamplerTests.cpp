#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "input/TouchResampler.hpp"

namespace haylen::input {

class TouchResamplerTest : public ::testing::Test {
  protected:
    using Type = platform::Event::Type;

    // The finger moves at this speed, in pixels per second, and a frame shows it this long before its refresh.
    static constexpr double kSpeed = 1200.0;
    static constexpr double kLatency = 0.005;

    [[nodiscard]] static platform::Event make(Type type, double seconds, std::initializer_list<math::Vec2> places) {
        platform::Event event{.type = type, .time = toTime(seconds)};
        for (const math::Vec2 place : places) {
            event.touches[event.touchCount] = {.id = event.touchCount + 1, .position = place, .changed = true};
            ++event.touchCount;
        }

        return event;
    }

    [[nodiscard]] static std::uint64_t toTime(double seconds) {
        return static_cast<std::uint64_t>(std::llround((seconds + 100.0) * 1.0e9));
    }

    // Hands the events on and keeps where the first finger went.
    std::vector<platform::Event> hear(std::span<const platform::Event> events) {
        std::vector<platform::Event> heard(events.begin(), events.end());
        if (!heard.empty() && heard.back().touchCount > 0) {
            place = heard.back().touches[0].position.x;
        }

        return heard;
    }

    std::vector<platform::Event> send(Type type, double seconds, std::initializer_list<math::Vec2> places, bool resampling = true) {
        return hear(resampler.take(make(type, seconds, places), resampling));
    }

    std::vector<platform::Event> frame(double refresh, bool resampling = true) {
        return hear(resampler.place(toTime(refresh), resampling));
    }

    // Moves the first finger at the speed from second 0, whose touches come at gaps of their own, over frames of 60 in a second.
    double move(const std::vector<double>& gaps, int frames) {
        static_cast<void>(frame(0.0));
        send(Type::TouchBegan, 0.0, {{}});
        double touch = gaps.front();
        std::size_t count = 1;
        for (int index = 1; index <= frames; ++index) {
            for (; touch <= index / 60.0; touch += gaps[count++ % gaps.size()]) {
                EXPECT_TRUE(send(Type::TouchMoved, touch, {{static_cast<float>(kSpeed * touch), 0.0F}}).empty());
                last = touch;
            }

            static_cast<void>(frame(index / 60.0));
            if (index > 2) {
                EXPECT_NEAR(place, kSpeed * (index / 60.0 - kLatency), 0.9) << "in frame " << index;
            }
        }

        return frames / 60.0;
    }

    TouchResampler resampler;
    float place = 0.0F;
    double last = 0.0;
};

TEST_F(TouchResamplerTest, PlacesASteadyFingerAtEvenStepsWhateverTheTimesOfItsTouches) {
    for (const std::vector<double>& gaps : {std::vector<double>{1.0 / 90.0}, {1.0 / 120.0}, {1.0 / 240.0}, {0.008, 0.009, 0.008}}) {
        SCOPED_TRACE("The first gap is " + std::to_string(gaps.front()));
        resampler.clear();
        move(gaps, 40);
    }
}

// A finger that rests goes back to its last touch and then tells nothing more, and one that never moved tells nothing at all.
TEST_F(TouchResamplerTest, LetsAFingerRestWhereTheScreenFeltIt) {
    const double seconds = move({0.008, 0.009, 0.008}, 10);
    const auto rest = static_cast<float>(kSpeed * last);
    for (int index = 1; index <= 3; ++index) {
        static_cast<void>(frame(seconds + index / 60.0));
        EXPECT_LE(place, rest + static_cast<float>(kSpeed * 0.0045)) << "in frame " << index;
    }

    EXPECT_EQ(place, rest);
    EXPECT_TRUE(frame(seconds + 0.1).empty());

    resampler.clear();
    send(Type::TouchBegan, 1.0, {{5.0F, 0.0F}});
    for (int index = 1; index <= 4; ++index) {
        send(Type::TouchMoved, 1.0 + index * 0.0083, {{5.0F, 0.0F}});
        for (const platform::Event& event : frame(1.0 + index / 60.0)) {
            EXPECT_FALSE(event.resampled);
            EXPECT_EQ(event.touches[0].position.x, 5.0F);
        }
    }
}

// The lift hands over every touch that waited and stands where the screen felt it.
TEST_F(TouchResamplerTest, LiftsAFingerWhereTheScreenFeltIt) {
    const double seconds = move({0.008, 0.009, 0.008}, 10);
    const float shown = place;
    EXPECT_TRUE(send(Type::TouchMoved, seconds + 0.004, {{204.8F, 0.0F}}).empty());
    const std::vector<platform::Event> lifted = send(Type::TouchEnded, seconds + 0.006, {{207.2F, 0.0F}});
    ASSERT_GE(lifted.size(), 2U);
    EXPECT_EQ(lifted.back().type, Type::TouchEnded);
    EXPECT_EQ(lifted.back().touches[0].position.x, 207.2F);
    EXPECT_EQ(lifted[lifted.size() - 2].touches[0].position.x, 204.8F);
    EXPECT_TRUE(std::ranges::none_of(lifted, &platform::Event::resampled));
    EXPECT_LT(place - shown, static_cast<float>(kSpeed * 0.012));
    EXPECT_TRUE(frame(seconds + 1.0 / 60.0).empty());
}

// The fingers of a pinch show at one moment, and the event names only the finger that moved.
TEST_F(TouchResamplerTest, PlacesTwoFingersAtOneMoment) {
    static_cast<void>(frame(0.0));
    send(Type::TouchBegan, 0.0, {{}, {500.0F, 0.0F}});
    for (const double touch : {0.007, 0.015, 0.024, 0.032}) {
        const auto way = static_cast<float>(600.0 * touch);
        send(Type::TouchMoved, touch, {{way, 0.0F}, {500.0F - way, 0.0F}});
    }

    const std::vector<platform::Event> pinched = frame(2.0 / 60.0);
    ASSERT_FALSE(pinched.empty());
    EXPECT_TRUE(pinched.back().resampled);
    ASSERT_EQ(pinched.back().touchCount, 2U);
    EXPECT_NEAR(pinched.back().touches[0].position.x, 600.0 * (2.0 / 60.0 - kLatency), 0.5);
    EXPECT_NEAR(pinched.back().touches[0].position.x + pinched.back().touches[1].position.x, 500.0F, 0.01F);

    // The first finger rests while the second one goes on.
    for (const double touch : {0.040, 0.048, 0.056}) {
        send(Type::TouchMoved, touch, {{19.2F, 0.0F}, {500.0F - static_cast<float>(600.0 * touch), 0.0F}});
    }

    static_cast<void>(frame(3.0 / 60.0));
    const std::vector<platform::Event> single = frame(4.0 / 60.0);
    ASSERT_FALSE(single.empty());
    EXPECT_TRUE(single.back().resampled);
    EXPECT_FALSE(single.back().touches[0].changed);
    EXPECT_TRUE(single.back().touches[1].changed);
}

// Nothing waits on a platform that tells no refresh, in an app that turned the setting off, and for touches that the app posts or that belong to another display.
TEST_F(TouchResamplerTest, HandsOverEveryTouchAtOnceWhereNothingTellsTheFrame) {
    send(Type::TouchBegan, 0.0, {{}});
    EXPECT_EQ(send(Type::TouchMoved, 0.01, {{1.0F, 0.0F}}).size(), 1U);
    static_cast<void>(frame(0.016));
    EXPECT_TRUE(send(Type::TouchMoved, 0.02, {{2.0F, 0.0F}}).empty());
    EXPECT_EQ(frame(0.033, false).size(), 1U);
    EXPECT_EQ(send(Type::TouchMoved, 0.03, {{3.0F, 0.0F}}, false).size(), 1U);

    platform::Event posted = make(Type::TouchMoved, 0.04, {{4.0F, 0.0F}});
    posted.posted = true;
    EXPECT_EQ(resampler.take(posted, true).size(), 1U);
    platform::Event elsewhere = make(Type::TouchMoved, 0.04, {{4.0F, 0.0F}});
    elsewhere.output = 2;
    EXPECT_EQ(resampler.take(elsewhere, true).size(), 1U);
}

} // namespace haylen::input
