#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/InterpolatorRegistry.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/MotionRegistry.hpp"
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
#include "haylen/tweens/InterpolatorProvider.hpp"
#include "haylen/tweens/InterpolatorsClient.hpp"
#include "haylen/tweens/LoopMode.hpp"
#include "haylen/tweens/MotionFactoryProvider.hpp"
#include "haylen/tweens/MotionProvider.hpp"
#include "haylen/tweens/MotionsClient.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenObject.hpp"
#include "haylen/tweens/TweenProvider.hpp"
#include "haylen/tweens/TweenTrackProvider.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "support/EngineFixture.hpp"
#include "tweens/ContractTrack.hpp"

namespace haylen::tweens {

// The tweens that plugins of every language play through `haylen.tweens.Tweens`, the easing curves, interpolators and motions they add through `haylen.tweens.Easings`, `Interpolators` and `Motions`, and the tracks of their own that they animate: a tween animates a property that a registered type marks with `animate`, asks for the frames it plays in, ends with its object or its owner, releases its callback once and refuses what it cannot play.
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

    // Holds the start of a value until half of the tween and then jumps to its end.
    class Step final : public InterpolatorProvider {
      public:
        [[nodiscard]] const core::Variant& interpolate(const core::Variant& from, const core::Variant& to, float progress) override {
            value = progress < 0.5F ? from : to;
            return value;
        }

        core::Variant value;
    };

    // Travels the straight line from the start of a value to its end times the factor that the tween gives the motion.
    class Scaled final : public MotionProvider {
      public:
        explicit Scaled(double by, int& counter) noexcept : factor(by), releases(counter) {}

        [[nodiscard]] const core::Variant& evaluate(const core::Variant& from, const core::Variant& to, float progress) override {
            const double start = from.getNumber();
            value = core::Variant::fromNumber(start + ((to.getNumber() - start) * progress * factor));
            return value;
        }
        [[nodiscard]] float getDistance(const core::Variant& from, const core::Variant& to) override {
            return static_cast<float>((to.getNumber() - from.getNumber()) * factor);
        }
        void release() noexcept override {
            ++releases;
        }

      private:
        double factor;
        int& releases;
        core::Variant value;
    };

    // Makes a motion of `Scaled` for each value of a tween, with the factor of its parameters.
    class ScaledFactory final : public MotionFactoryProvider {
      public:
        [[nodiscard]] MotionClient make(const core::Variant& parameters) override {
            made.push_back(std::make_unique<Scaled>(parameters.getNumber(), releases));
            return made.back()->getClient();
        }

        std::vector<std::unique_ptr<Scaled>> made;
        int releases = 0;
    };

    // A track of a plugin, which writes the progress of its tween into a value of its own.
    class Meter final : public TweenTrackProvider {
      public:
        void begin() override {
            ++begins;
        }
        void render(float value, std::int32_t) override {
            progress = value;
        }
        [[nodiscard]] float getDistance() noexcept override {
            return 1.0F;
        }
        void release() noexcept override {
            ++releases;
        }

        int begins = 0;
        float progress = 0.0F;
        int releases = 0;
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
        [[nodiscard]] bool isActive() noexcept override {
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
        return {.from = core::Variant(), .to = core::Variant::fromNumber(value), .duration = 1.0F, .delay = 0.0F, .ease = "", .interpolator = "", .motion = "", .motionParameters = core::Variant(), .repeatCount = 0, .repeatDelay = 0.0F, .loopMode = LoopMode::Restart, .processMode = core::ProcessMode::Inherit, .parent = {}, .unscaled = false, .tag = "", .target = target, .owner = 0, .next = nullptr};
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
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0)));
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

// A plugin scrubs a tween, slows it alone, plays it back to its start and waits between its loops.
TEST_F(TweensTest, MovesTurnsAndSlowsATweenByItsHandle) {
    Lamp lamp;
    TweensClient::Options options = optionsTo(8.0);
    options.repeatCount = 1;
    options.repeatDelay = 1.0F;
    const HaylenHandle tween = tweens.animate(instanceOf(lamp), "brightness", record(), options);
    tweens.seek(tween, 0.5F);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);

    // The whole of two loops of a second with a second between them is three seconds, so the middle lies in the wait.
    tweens.setProgress(tween, 0.5F);
    EXPECT_DOUBLE_EQ(tweens.getState(tween).time, 1.5);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);

    tweens.restart(tween);
    tweens.setTweenTimeScale(tween, 2.0F);
    // No frame of a sixteenth of a second fills the fixed steps that a frame may run, so each one hands on its whole time to the bit.
    fixture.frames(4, 0.0625);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    tweens.reverse(tween);
    fixture.frames(2, 0.0625);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    const TweensClient::State state = tweens.getState(tween);
    EXPECT_TRUE(state.reversed);
    EXPECT_FALSE(state.paused);
    EXPECT_FLOAT_EQ(state.duration, 1.0F);
    EXPECT_FLOAT_EQ(state.timeScale, 2.0F);

    fixture.frames(2, 0.0625);
    EXPECT_DOUBLE_EQ(lamp.brightness, 0.0);
    EXPECT_EQ(endings, std::vector<bool>{true});
    EXPECT_EQ(resultOf([&] { tweens.restart(tween); }), HAYLEN_RESULT_STALE);
}

// The time scale of a tag slows every tween with the tag, and cancelling the tag ends them.
TEST_F(TweensTest, ScalesAndCancelsTheTweensOfATag) {
    Lamp lamp;
    TweensClient::Options options = optionsTo(8.0);
    options.tag = "lights";
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", {}, options));
    tweens.setTagTimeScale("lights", 0.5F);
    EXPECT_FLOAT_EQ(tweens.getTagTimeScale("lights"), 0.5F);
    EXPECT_FLOAT_EQ(tweens.getTagTimeScale("other"), 1.0F);

    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    tweens.cancelTag("lights");
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    EXPECT_EQ(tweens.getCount(), 0U);
    EXPECT_EQ(resultOf([&] { tweens.setTagTimeScale("lights", -1.0F); }), HAYLEN_RESULT_INVALID);
}

// The end of the owner of the object stops the tween before it writes again, as an object that is no longer usable does.
TEST_F(TweensTest, EndsATweenWithItsObjectAndRefusesWhatItCannotPlay) {
    Lamp lamp;
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0)));
    fixture.frames(4, 0.125);
    lifetimes.end(target);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    EXPECT_EQ(endings, std::vector<bool>{false});
    EXPECT_EQ(releases, 1);

    target = lifetimes.create({.parent = 0, .next = nullptr});
    TweensClient::Options options = optionsTo(8.0);
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate(instanceOf(lamp), "missing", record(), options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate({.type = lamps->getId(), .pointer = nullptr}, "brightness", record(), options)); }), HAYLEN_RESULT_INVALID);

    options.to = core::Variant();
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), options)); }), HAYLEN_RESULT_INVALID);

    options = optionsTo(8.0);
    options.target = 0;
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), options)); }), HAYLEN_RESULT_INVALID);

    options = optionsTo(8.0);
    options.ease = "wobble";
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), options)); }), HAYLEN_RESULT_INVALID);

    lamp.lit = false;
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), optionsTo(8.0))); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(releases, 7);

    // A call without its object never reaches the service, and what it handed over is released all the same.
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animateTrack(TweenTrackClient(), record(), optionsTo(8.0))); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(releases, 8);
}

// The service plays the tweens that the engine made whole, such as the tweens of scripts, makes one the only tween of its fields and acts on every tween of a tag, while it refuses a tween of another implementation.
TEST_F(TweensTest, PlaysTheTweensOfTheEngineAndActsOnTheirTags) {
    Lamp lamp;
    const std::shared_ptr<core::PropertyTween> older = makeTween(lamp, 8.0);
    static_cast<void>(tweens.play(TweenObject::lend(older)));
    const HaylenHandle newer = tweens.play(TweenObject::lend(makeTween(lamp, 16.0)));
    tweens.overwrite(newer);
    EXPECT_FALSE(older->isActive());
    EXPECT_EQ(tweens.getCount(), 1U);

    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);
    tweens.pauseTag("lights");
    fixture.frames(2, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);
    tweens.resumeTag("lights");
    tweens.completeTag("lights", {.callbacks = true, .next = nullptr});
    EXPECT_DOUBLE_EQ(lamp.brightness, 16.0);

    const std::shared_ptr<core::PropertyTween> cancelled = makeTween(lamp, 0.0);
    static_cast<void>(tweens.play(TweenObject::lend(cancelled)));
    tweens.cancelAll();
    EXPECT_FALSE(cancelled->isActive());

    const HaylenHandle timeline = tweens.play(TweenObject::lend(std::make_shared<core::Timeline>()));
    EXPECT_EQ(resultOf([&] { tweens.overwrite(timeline); }), HAYLEN_RESULT_UNSUPPORTED);
    Foreign foreign;
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.play(foreign.getClient())); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(foreign.releases, 1);
}

// A tween of the mode `inherit` follows the mode of its parent in every update and releases it once it ended.
TEST_F(TweensTest, FollowsTheModeOfItsParent) {
    Lamp lamp;
    ParentSource parent;
    TweensClient::Options options = optionsTo(8.0);
    options.parent = parent.getClient();
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", {}, options));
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
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", {}, options));
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    fixture.frames(4, 0.125);

    EXPECT_EQ(resultOf([&] { easings.add("test.square", square.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { easings.add("haylen.square", square.getClient(), owner); }), HAYLEN_RESULT_INVALID);

    // A curve of the name of a standard one answers it until it leaves, while the full name keeps the standard one.
    const auto quarter = [this](std::string_view name) { return engine->getService<core::EasingRegistry>().resolve(name).apply(0.25F); };
    const HaylenHandle covering = easings.add("cubicIn", square.getClient(), owner);
    EXPECT_FLOAT_EQ(quarter("cubicIn"), 0.0625F);
    EXPECT_FLOAT_EQ(quarter("haylen.cubicIn"), 0.015625F);
    easings.remove(covering);
    EXPECT_FLOAT_EQ(quarter("cubicIn"), 0.015625F);
    easings.remove(curve);
    EXPECT_FALSE(engine->getService<core::EasingRegistry>().find("test.square").has_value());
    EXPECT_EQ(resultOf([&] { easings.remove(curve); }), HAYLEN_RESULT_STALE);

    // An owner that retires gives the name on, and the handle of its curve removes that curve alone.
    const HaylenHandle old = easings.add("test.square", square.getClient(), owner);
    const HaylenOwner next = lifetimes.create({.parent = 0, .next = nullptr});
    lifetimes.retire(owner);
    easings.add("test.square", square.getClient(), next);
    easings.remove(old);
    lifetimes.end(owner);
    EXPECT_TRUE(engine->getService<core::EasingRegistry>().find("test.square").has_value());
    lifetimes.end(next);
    EXPECT_FALSE(engine->getService<core::EasingRegistry>().find("test.square").has_value());
}

// An interpolator that a plugin adds blends the values of the tweens that name it in place of the blend of their kind, and goes with its owner.
TEST_F(TweensTest, BlendsWithTheInterpolatorsThatPluginsAdd) {
    const InterpolatorsClient interpolators(engine->findObject(core::Names::intern(InterpolatorsClient::kName)));
    ASSERT_TRUE(interpolators.isPresent());
    Step step;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle added = interpolators.add("test.step", step.getClient(), owner);

    Lamp lamp;
    TweensClient::Options options = optionsTo(8.0);
    options.interpolator = "test.step";
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", {}, options));
    fixture.frames(3, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 0.0);
    fixture.frames(1, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);

    EXPECT_EQ(resultOf([&] { interpolators.add("test.step", step.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    interpolators.remove(added);
    EXPECT_THROW(static_cast<void>(engine->getService<core::InterpolatorRegistry>().resolve("test.step")), std::invalid_argument);
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", {}, options)); }), HAYLEN_RESULT_INVALID);

    interpolators.add("test.step", step.getClient(), owner);
    lifetimes.end(owner);
    EXPECT_THROW(static_cast<void>(engine->getService<core::InterpolatorRegistry>().resolve("test.step")), std::invalid_argument);
}

// A motion that a plugin adds moves the values of the tweens that name it with the parameters of each tween, and every value releases the motion that the plugin made for it once its tween ends.
TEST_F(TweensTest, MovesAlongTheMotionsThatPluginsAdd) {
    const MotionsClient motions(engine->findObject(core::Names::intern(MotionsClient::kName)));
    ASSERT_TRUE(motions.isPresent());
    ScaledFactory factory;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle added = motions.add("test.scaled", factory.getClient(), owner);

    Lamp lamp;
    TweensClient::Options options = optionsTo(8.0);
    options.motion = "test.scaled";
    options.motionParameters = core::Variant::fromNumber(0.5);
    static_cast<void>(tweens.animate(instanceOf(lamp), "brightness", record(), options));
    ASSERT_EQ(factory.made.size(), 1U);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 2.0);
    fixture.frames(4, 0.125);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    EXPECT_EQ(endings, std::vector<bool>{true});
    EXPECT_EQ(factory.releases, 1);

    motions.remove(added);
    EXPECT_THROW(static_cast<void>(engine->getService<core::MotionRegistry>().make("test.scaled", core::Variant::fromNumber(1.0))), std::invalid_argument);
    lifetimes.end(owner);
}

// A track of a plugin takes the progress of its tween, and the tween releases it once, when it ends or when the service refuses it.
TEST_F(TweensTest, AnimatesTheTracksOfPlugins) {
    Meter meter;
    TweensClient::Options options = optionsTo(8.0);
    options.to = core::Variant();
    static_cast<void>(tweens.animateTrack(meter.getClient(), record(), options));
    fixture.frames(4, 0.125);
    EXPECT_EQ(meter.begins, 1);
    EXPECT_FLOAT_EQ(meter.progress, 0.5F);
    fixture.frames(4, 0.125);
    EXPECT_FLOAT_EQ(meter.progress, 1.0F);
    EXPECT_EQ(endings, std::vector<bool>{true});
    EXPECT_EQ(meter.releases, 1);

    Meter refused;
    options.motion = "test.scaled";
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animateTrack(refused.getClient(), {}, options)); }), HAYLEN_RESULT_INVALID);
    options.motion = "";
    options.target = 0;
    ParentSource parent;
    options.parent = parent.getClient();
    EXPECT_EQ(resultOf([&] { static_cast<void>(tweens.animateTrack(refused.getClient(), {}, options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refused.releases, 2);
    EXPECT_EQ(parent.releases, 1);
}

// A track of C without `getDistance` serves a tween of a duration, which never asks for the distance, and fails a tween of a speed with the reason in place of a jump to its end.
TEST_F(TweensTest, ATrackWithoutADistanceFailsATweenOfASpeedAlone) {
    HaylenTweensTweenTrackTable table{};
    // clang-format off
    table.begin = [](void*, HaylenError*) { return HaylenResult{HAYLEN_RESULT_OK}; };
    table.render = [](void* self, float progress, std::int32_t, HaylenError*) {
        *static_cast<float*>(self) = progress;
        return HaylenResult{HAYLEN_RESULT_OK};
    };
    table.release = [](void*) {};
    // clang-format on
    float progress = -1.0F;

    core::PropertyTween timed(2.0F);
    timed.addTrack(std::make_unique<ContractTrack>(TweenTrackClient({&table, &progress})));
    timed.renderStart();
    EXPECT_FLOAT_EQ(timed.getDuration(), 2.0F);
    EXPECT_FLOAT_EQ(progress, 0.0F);

    core::PropertyTween paced(2.0F, {.speedBased = true});
    paced.addTrack(std::make_unique<ContractTrack>(TweenTrackClient({&table, &progress})));
    try {
        paced.renderStart();
        ADD_FAILURE() << "A tween of a speed played a track without a distance.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_STREQ(error.what(), "The track tells no distance, so its tween takes a duration and no speed.");
    }
}

} // namespace haylen::tweens
