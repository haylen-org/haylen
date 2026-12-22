#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceProvider.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Timeline.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/EasingProvider.hpp"
#include "haylen/tweens/EasingsClient.hpp"
#include "haylen/tweens/LoopMode.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenObject.hpp"
#include "haylen/tweens/TweenProvider.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::tweens {

// The tweens that plugins of every language play through `haylen.tweens.Tweens` and the easing curves they add through `haylen.tweens.Easings`: a tween animates a property that a registered type marks with `animate`, asks for the frames it plays in, ends with its object or its owner, releases its callback once and refuses what it cannot play.
class TweensTest : public ::testing::Test {
  protected:
    class Lamp final {
      public:
        static void describe(core::TypeBuilder<Lamp>& type) {
            type.name("TestLamp").validity<&Lamp::isLit>();
            type.property<&Lamp::getBrightness, &Lamp::setBrightness>("brightness", {.flags = {.animate = true}});
        }

        [[nodiscard]] double getBrightness() const noexcept {
            return brightness;
        }
        void setBrightness(double value) noexcept {
            brightness = value;
        }
        [[nodiscard]] bool isLit() const noexcept {
            return lit;
        }

        double brightness = 0.0;
        bool lit = true;
    };

    // A curve that eases by the square of the progress.
    class Square final : public EasingProvider {
      public:
        [[nodiscard]] float apply(float progress) noexcept override {
            return progress * progress;
        }
    };

    // A tween of another implementation, which the service of the engine refuses and releases.
    class Foreign final : public TweenProvider {
      public:
        [[nodiscard]] std::string_view getTag() noexcept override {
            return {};
        }
        [[nodiscard]] core::ProcessMode getProcessMode() noexcept override {
            return core::ProcessMode::Pausable;
        }
        [[nodiscard]] TweenClient::TimeSource getTimeSource() noexcept override {
            return TweenClient::TimeSource::Scaled;
        }
        [[nodiscard]] core::MotionReduction getMotionReduction() noexcept override {
            return core::MotionReduction::Keep;
        }
        [[nodiscard]] bool isPlaying() noexcept override {
            return true;
        }
        [[nodiscard]] bool isAlive() noexcept override {
            return true;
        }
        [[nodiscard]] bool isOwnerEnded() noexcept override {
            return false;
        }
        void advance(float) override {}
        void complete(bool) override {}
        void cancel() override {}
        void pause() noexcept override {}
        void resume() noexcept override {}
        void release() noexcept override {
            ++releases;
        }

        int releases = 0;
    };

    // The mode of a parent that a test changes.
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

    void SetUp() override {
        engine = &fixture.engine();
        lamps = &engine->getTypes().add<Lamp>();
        tweens = TweensClient(engine->findObject(core::Names::intern(TweensClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        target = lifetimes.create({.parent = 0, .next = nullptr});
    }

    void TearDown() override {
        lifetimes.end(target);
    }

    [[nodiscard]] HaylenInstance instanceOf(Lamp& lamp) const noexcept {
        return {.type = lamps->getId(), .pointer = &lamp};
    }

    // Makes a tween of the engine that animates the brightness of the lamp to the value in one second.
    [[nodiscard]] std::shared_ptr<core::PropertyTween> makeTween(Lamp& lamp, double value) const {
        auto tween = std::make_shared<core::PropertyTween>(1.0F);
        tween->addTrack(core::PropertyTrack::forProperty(*lamps, &lamp, "brightness", lampOwner.getLifetime(), core::TweenProperty::to(core::Variant::fromNumber(value))));
        tween->setTag("lights");
        return tween;
    }

    [[nodiscard]] TweensClient::Options optionsTo(double value) const {
        return {.from = core::Variant(), .to = core::Variant::fromNumber(value), .duration = 1.0F, .delay = 0.0F, .ease = "", .repeatCount = 0, .loopMode = LoopMode::Restart, .processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .tag = "", .target = target, .owner = 0, .next = nullptr};
    }

    [[nodiscard]] HaylenCallback record() {
        auto witness = std::make_shared<Witness>(releases);
        return core::ContractCallback::make<TweensClient::Finished>([this, witness](const TweensClient::Finished& finished) { endings.push_back(finished.completed); });
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // The app redraws on change, so every tween that plays asks for its frames, and a tween that did not would not move.
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Tweens", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}};
    core::Engine* engine = nullptr;
    const core::TypeDescriptor* lamps = nullptr;
    TweensClient tweens;
    core::LifetimesClient lifetimes;
    HaylenOwner target = 0;
    core::LifetimeSource lampOwner;
    std::vector<bool> endings;
    int releases = 0;
};

TEST_F(TweensTest, AnimatesAPropertyAndReleasesItsCallbackOnce) {
    ASSERT_TRUE(tweens.isPresent());
    Lamp lamp;
    (void)tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0));
    EXPECT_EQ(tweens.getCount(), 1U);

    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);
    EXPECT_EQ(endings, std::vector<bool>{true});
    EXPECT_EQ(releases, 1);
    EXPECT_EQ(tweens.getCount(), 0U);
}

// A paused tween keeps its place, a cancelled one hears that it did not complete, and its handle goes stale.
TEST_F(TweensTest, PausesResumesAndCancelsATweenByItsHandle) {
    Lamp lamp;
    const HaylenHandle tween = tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0));
    tweens.pause(tween);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 0.0);

    tweens.resume(tween);
    fixture.frames(2, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);

    tweens.cancel(tween);
    EXPECT_EQ(endings, std::vector<bool>{false});
    fixture.frames(2, 0.125);
    EXPECT_EQ(releases, 1);
    EXPECT_EQ(resultOf([&] { tweens.complete(tween); }), HAYLEN_RESULT_STALE);
}

// The time scale of a tag slows every tween with the tag, and cancelling the tag ends them.
TEST_F(TweensTest, ScalesAndCancelsTheTweensOfATag) {
    Lamp lamp;
    TweensClient::Options options = optionsTo(8.0);
    options.tag = "lights";
    (void)tweens.animate(instanceOf(lamp), "brightness", {}, options);
    tweens.setTimeScale("lights", 0.5F);
    EXPECT_FLOAT_EQ(tweens.getTimeScale("lights"), 0.5F);
    EXPECT_FLOAT_EQ(tweens.getTimeScale("other"), 1.0F);

    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    tweens.cancelTag("lights");
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    EXPECT_EQ(tweens.getCount(), 0U);
    EXPECT_EQ(resultOf([&] { tweens.setTimeScale("lights", -1.0F); }), HAYLEN_RESULT_INVALID);
}

// The end of the owner of the object stops the tween before it writes again, as an object that is no longer usable does.
TEST_F(TweensTest, EndsATweenWithItsObjectAndRefusesWhatItCannotPlay) {
    Lamp lamp;
    (void)tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0));
    fixture.frames(4, 0.125);
    lifetimes.end(target);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    EXPECT_EQ(endings, std::vector<bool>{false});
    EXPECT_EQ(releases, 1);

    target = lifetimes.create({.parent = 0, .next = nullptr});
    TweensClient::Options options = optionsTo(8.0);
    EXPECT_EQ(resultOf([&] { (void)tweens.animate(instanceOf(lamp), "missing", record(), options); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { (void)tweens.animate({.type = lamps->getId(), .pointer = nullptr}, "brightness", record(), options); }), HAYLEN_RESULT_INVALID);

    options.to = core::Variant();
    EXPECT_EQ(resultOf([&] { (void)tweens.animate(instanceOf(lamp), "brightness", record(), options); }), HAYLEN_RESULT_INVALID);

    options = optionsTo(8.0);
    options.target = 0;
    EXPECT_EQ(resultOf([&] { (void)tweens.animate(instanceOf(lamp), "brightness", record(), options); }), HAYLEN_RESULT_INVALID);

    options = optionsTo(8.0);
    options.ease = "wobble";
    EXPECT_EQ(resultOf([&] { (void)tweens.animate(instanceOf(lamp), "brightness", record(), options); }), HAYLEN_RESULT_INVALID);

    lamp.lit = false;
    EXPECT_EQ(resultOf([&] { (void)tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0)); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(releases, 7);
}

// The service plays the tweens that the engine made whole, such as the tweens of scripts, makes one the only tween of its fields and acts on every tween of a tag, while it refuses a tween of another implementation.
TEST_F(TweensTest, PlaysTheTweensOfTheEngineAndActsOnTheirTags) {
    Lamp lamp;
    const std::shared_ptr<core::PropertyTween> older = makeTween(lamp, 8.0);
    (void)tweens.play(TweenObject::lend(older));
    const HaylenHandle newer = tweens.play(TweenObject::lend(makeTween(lamp, 16.0)));
    tweens.overwrite(newer);
    EXPECT_FALSE(older->isAlive());
    EXPECT_EQ(tweens.getCount(), 1U);

    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);
    tweens.pauseTag("lights");
    fixture.frames(2, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);
    tweens.resumeTag("lights");
    tweens.completeTag("lights", {.withCallbacks = true, .next = nullptr});
    EXPECT_DOUBLE_EQ(lamp.brightness, 16.0);

    const std::shared_ptr<core::PropertyTween> cancelled = makeTween(lamp, 0.0);
    (void)tweens.play(TweenObject::lend(cancelled));
    tweens.cancelAll();
    EXPECT_FALSE(cancelled->isAlive());

    const HaylenHandle timeline = tweens.play(TweenObject::lend(std::make_shared<core::Timeline>()));
    EXPECT_EQ(resultOf([&] { tweens.overwrite(timeline); }), HAYLEN_RESULT_UNSUPPORTED);
    Foreign foreign;
    EXPECT_EQ(resultOf([&] { (void)tweens.play(foreign.getClient()); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(foreign.releases, 1);
}

// A tween of the mode `inherit` follows the mode of its parent in every update and releases it once it ended.
TEST_F(TweensTest, FollowsTheModeOfItsParent) {
    Lamp lamp;
    ParentSource parent;
    TweensClient::Options options = optionsTo(8.0);
    options.parent = parent.getClient();
    (void)tweens.animate(instanceOf(lamp), "brightness", {}, options);
    engine->setPaused(true);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    parent.mode = core::ProcessMode::Pausable;
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);

    parent.mode = core::ProcessMode::Always;
    fixture.frames(5, 0.125);
    EXPECT_EQ(parent.releases, 1);
}

// A curve that a plugin adds eases the tweens that name it, from plugins and from C++, and goes with its owner.
TEST_F(TweensTest, EasesWithTheCurvesThatPluginsAdd) {
    const EasingsClient easings(engine->findObject(core::Names::intern(EasingsClient::kName)));
    ASSERT_TRUE(easings.isPresent());
    Square square;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle curve = easings.add("test.square", square.getClient(), owner);
    EXPECT_FLOAT_EQ(engine->getService<core::EasingRegistry>().resolve("test.square").apply(0.5F), 0.25F);

    Lamp lamp;
    TweensClient::Options options = optionsTo(8.0);
    options.ease = "test.square";
    (void)tweens.animate(instanceOf(lamp), "brightness", {}, options);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    fixture.frames(4, 0.125);

    EXPECT_EQ(resultOf([&] { (void)easings.add("test.square", square.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { (void)easings.add("quadOut", square.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    easings.remove(curve);
    EXPECT_EQ(engine->getService<core::EasingRegistry>().find("test.square"), nullptr);
    EXPECT_EQ(resultOf([&] { easings.remove(curve); }), HAYLEN_RESULT_STALE);

    (void)easings.add("test.square", square.getClient(), owner);
    lifetimes.end(owner);
    EXPECT_EQ(engine->getService<core::EasingRegistry>().find("test.square"), nullptr);
}

} // namespace haylen::tweens
