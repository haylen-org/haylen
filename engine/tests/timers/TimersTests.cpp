#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceProvider.hpp"
#include "haylen/timers/TimersClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::timers {

// The timers that plugins of every language start through `haylen.timers.Timers`: they fire on the frame thread with their handles, end with their owners, release their callbacks once and refuse what they cannot run.
class TimersTest : public ::testing::Test {
  protected:
    // Counts the releases of the callbacks that hold it.
    class Witness final {
      public:
        explicit Witness(int& counter) noexcept : releases(counter) {}
        Witness(const Witness&) = delete;
        Witness& operator=(const Witness&) = delete;
        ~Witness() {
            ++releases;
        }

      private:
        int& releases;
    };

    // The mode of a parent that a test changes, which counts its releases.
    class ParentSource final : public core::ProcessModeSourceProvider {
      public:
        [[nodiscard]] core::ProcessMode getProcessMode() noexcept override {
            return mode;
        }

        void release() noexcept override {
            ++releases;
        }

        core::ProcessMode mode = core::ProcessMode::Always;
        int releases = 0;
    };

    [[nodiscard]] static TimersClient findTimers(const core::Engine& engine) {
        return TimersClient(engine.findObject(core::Names::intern(TimersClient::kName)));
    }

    [[nodiscard]] HaylenCallback record() {
        auto witness = std::make_shared<Witness>(releases);
        return core::ContractCallback::make<TimersClient::Fired>([this, witness](const TimersClient::Fired& fired) { firings.push_back(fired.timer); });
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    std::vector<HaylenHandle> firings;
    int releases = 0;
};

TEST_F(TimersTest, FiresTimersWithTheirHandlesAndReleasesTheirCallbacksOnce) {
    test::EngineFixture fixture;
    const TimersClient timers = findTimers(fixture.engine());
    ASSERT_TRUE(timers.isPresent());

    const TimersClient::Options options{.processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = -1, .owner = 0, .next = nullptr};
    const HaylenHandle once = timers.after(0.25, record(), options);
    const HaylenHandle twice = timers.every(0.1, record(), {.processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = 2, .owner = 0, .next = nullptr});
    const HaylenHandle paused = timers.every(0.1, record(), options);
    timers.pause(paused);
    EXPECT_EQ(timers.getCount(), 3U);

    fixture.frames(3, 0.1);
    EXPECT_EQ(firings, (std::vector<HaylenHandle>{twice, twice, once}));
    EXPECT_EQ(releases, 2);
    EXPECT_EQ(resultOf([&] { timers.cancel(once); }), HAYLEN_RESULT_STALE);

    // A paused timer keeps its time, and a cancelled one releases its callback once the update that follows ends.
    firings.clear();
    timers.resume(paused);
    fixture.frames(1, 0.1);
    EXPECT_EQ(firings, std::vector<HaylenHandle>{paused});
    timers.cancel(paused);
    EXPECT_EQ(resultOf([&] { timers.pause(paused); }), HAYLEN_RESULT_STALE);
    fixture.frames(1, 0.01);
    EXPECT_EQ(releases, 3);
    EXPECT_EQ(timers.getCount(), 0U);
}

TEST_F(TimersTest, EndsTheTimersOfAnOwnerAndRefusesWhatItCannotRun) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const TimersClient timers = findTimers(engine);
    const core::LifetimesClient lifetimes(engine.findObject(core::Names::intern(core::LifetimesClient::kName)));
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});

    static_cast<void>(timers.every(0.1, record(), {.processMode = core::ProcessMode::Always, .parent = {}, .unscaled = true, .count = -1, .owner = owner, .next = nullptr}));
    fixture.frames(1, 0.1);
    EXPECT_EQ(firings.size(), 1U);
    lifetimes.end(owner);
    EXPECT_EQ(releases, 1);

    // A cancelled timer never runs, and the end of its owner releases its callback before any update follows.
    const HaylenOwner other = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle cancelled = timers.every(0.1, record(), {.processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = -1, .owner = other, .next = nullptr});
    timers.cancel(cancelled);
    lifetimes.end(other);
    EXPECT_EQ(releases, 2);
    fixture.frames(2, 0.1);
    EXPECT_EQ(firings.size(), 1U);

    const TimersClient::Options options{.processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = 0, .owner = 0, .next = nullptr};
    EXPECT_EQ(resultOf([&] { static_cast<void>(timers.every(0.1, record(), options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(timers.after(std::numeric_limits<double>::infinity(), record(), options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(timers.after(0.1, {}, options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(timers.after(0.1, record(), {.processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = 0, .owner = owner, .next = nullptr})); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { timers.pause(99); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(releases, 5);
}

// A timer of the mode `inherit` follows the mode of its parent in every update, and its handle tells whether it lives and is paused.
TEST_F(TimersTest, FollowsTheModeOfItsParentAndTellsItsState) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const TimersClient timers = findTimers(engine);
    ParentSource parent;

    const HaylenHandle timer = timers.every(0.1, record(), {.processMode = core::ProcessMode::Inherit, .parent = parent.getClient(), .unscaled = false, .count = -1, .owner = 0, .next = nullptr});
    engine.setPaused(true);
    fixture.frames(1, 0.1);
    EXPECT_EQ(firings.size(), 1U);
    parent.mode = core::ProcessMode::Pausable;
    fixture.frames(1, 0.1);
    EXPECT_EQ(firings.size(), 1U);

    EXPECT_TRUE(timers.isActive(timer));
    EXPECT_FALSE(timers.isPaused(timer));
    timers.pause(timer);
    EXPECT_TRUE(timers.isPaused(timer));
    timers.cancel(timer);
    fixture.frames(1, 0.01);
    EXPECT_FALSE(timers.isActive(timer));
    EXPECT_FALSE(timers.isPaused(timer));
    EXPECT_EQ(parent.releases, 1);

    // A refused timer releases its parent too.
    const TimersClient::Options refused{.processMode = core::ProcessMode::Inherit, .parent = parent.getClient(), .unscaled = false, .count = 0, .owner = 0, .next = nullptr};
    EXPECT_EQ(resultOf([&] { static_cast<void>(timers.every(0.1, record(), refused)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(parent.releases, 2);
}

// A timer counts the frames that an app that redraws on change skips, and asks for the frame that fires it.
TEST_F(TimersTest, AsksAnAppThatRedrawsOnChangeForTheFrameThatFiresATimer) {
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Timers", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}});
    const TimersClient timers = findTimers(fixture.engine());
    static_cast<void>(timers.every(0.5, record(), {.processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .count = -1, .owner = 0, .next = nullptr}));

    // No frame of a sixteenth of a second fills the fixed steps that a frame may run, so each one hands on its whole time to the bit.
    fixture.frames(32, 0.0625);
    EXPECT_EQ(firings.size(), 4U);
}

} // namespace haylen::timers
