#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TweenScheduler.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::core {

// The tweens of a simulation animate the properties of registered types by the steps it counts, and its snapshots take them back.
class TweenSchedulerTest : public ::testing::Test {
  protected:
    class Lamp final {
      public:
        static void describe(TypeBuilder<Lamp>& type) {
            type.name("TestStepLamp");
            type.property<&Lamp::getBrightness, &Lamp::setBrightness>("brightness", {.flags = {.animate = true}});
        }

        [[nodiscard]] double getBrightness() const noexcept {
            return brightness;
        }
        void setBrightness(double value) noexcept {
            brightness = value;
        }

        double brightness = 0.0;
        LifetimeSource lifetime;
    };

    void SetUp() override {
        types.add<Lamp>();
    }

    [[nodiscard]] TweenScheduler::Value brightness(TweenProperty property) {
        return {.access = PropertyTrack::accessProperty(types.get<Lamp>(), &lamp, "brightness"), .property = std::move(property)};
    }

    Connection add(TweenProperty property, float seconds, TweenScheduler::Options options) {
        std::vector<TweenScheduler::Value> values;
        values.push_back(brightness(std::move(property)));
        return scheduler.add(lamp.lifetime.getLifetime(), std::move(values), seconds, std::move(options));
    }

    TypeRegistry types;
    Lamp lamp;
    TweenScheduler scheduler;
};

TEST_F(TweenSchedulerTest, PlaysItsDelayLoopsAndCompletionByTheSteps) {
    int completions = 0;
    add(TweenProperty::to(Variant::fromNumber(8.0)), 1.0F, {.delay = 0.5F, .repeatCount = 1, .loopMode = tweens::LoopMode::PingPong, .complete = [&completions] { ++completions; }});

    std::vector<double> seen;
    for (int step = 0; step < 11; ++step) {
        scheduler.advance(0.25F);
        seen.push_back(lamp.brightness);
    }

    EXPECT_EQ(seen, (std::vector<double>{0.0, 0.0, 2.0, 4.0, 6.0, 8.0, 6.0, 4.0, 2.0, 0.0, 0.0}));
    EXPECT_EQ(completions, 1);
    EXPECT_EQ(scheduler.size(), 0U);
}

// A restore brings back the tweens of the step with their starts, also one that completed since then, and the steps that play again reach the same values, hashes and completions.
TEST_F(TweenSchedulerTest, RestoresTheTweensOfAStepAndPlaysThemAgainAlike) {
    StatePart<TweenScheduler> part(scheduler);
    int completions = 0;
    add(TweenProperty::by(Variant::fromNumber(4.0)), 1.0F, {.ease = math::EasingCurve(math::Easing::Type::QuadInOut), .complete = [&completions] { ++completions; }});
    lamp.brightness = 1.0;

    std::vector<std::uint64_t> hashes;
    std::vector<double> values;
    for (std::uint64_t step = 1; step <= 6; ++step) {
        scheduler.advance(0.25F);
        hashes.push_back(part.save(step));
        values.push_back(lamp.brightness);
    }

    EXPECT_EQ(completions, 1);
    EXPECT_DOUBLE_EQ(values[3], 5.0);
    const Connection later = add(TweenProperty::to(Variant::fromNumber(0.0)), 1.0F, {});

    part.restore(2);
    lamp.brightness = values[1];
    EXPECT_FALSE(later.isConnected());
    EXPECT_EQ(scheduler.size(), 1U);
    for (std::uint64_t step = 3; step <= 6; ++step) {
        scheduler.advance(0.25F);
        EXPECT_EQ(part.save(step), hashes[step - 1]) << step;
        EXPECT_EQ(lamp.brightness, values[step - 1]) << step;
    }

    EXPECT_EQ(completions, 2);
}

TEST_F(TweenSchedulerTest, StartsFromTweensAtOnceAndRefusesWhatCannotRun) {
    lamp.brightness = 3.0;
    Connection connection = add(TweenProperty::from(Variant::fromNumber(9.0)), 1.0F, {.delay = 1.0F, .complete = [this] { scheduler.restore({}); }});
    EXPECT_DOUBLE_EQ(lamp.brightness, 9.0);

    connection.setBlocked(true);
    scheduler.advance(2.0F);
    EXPECT_DOUBLE_EQ(lamp.brightness, 9.0);

    connection.setBlocked(false);
    EXPECT_THROW(scheduler.advance(2.0F), std::logic_error);
    EXPECT_DOUBLE_EQ(lamp.brightness, 3.0);

    EXPECT_THROW(scheduler.advance(-1.0F), std::invalid_argument);
    EXPECT_THROW(add(TweenProperty::to(Variant::fromNumber(1.0)), 0.0F, {}), std::invalid_argument);
    EXPECT_THROW(scheduler.add(lamp.lifetime.getLifetime(), {}, 1.0F, {}), std::invalid_argument);
}

// A step inside a step would end the tweens that the outer one still walks.
TEST_F(TweenSchedulerTest, RefusesAStepFromTheCompletionOfATween) {
    int completions = 0;
    // clang-format off
    add(TweenProperty::to(Variant::fromNumber(1.0)), 0.1F, {.complete = [&] {
        ++completions;
        EXPECT_THROW(scheduler.advance(1.0F), std::logic_error);
    }});
    // clang-format on
    add(TweenProperty::to(Variant::fromNumber(2.0)), 0.1F, {.complete = [&] { ++completions; }});
    scheduler.advance(0.1F);
    EXPECT_EQ(completions, 2);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
}

} // namespace haylen::core
