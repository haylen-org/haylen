#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/TweenRig.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Timeline.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenMotion.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantMath.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

TEST(VariantMathTest, MixesEveryKind) {
    using Interpolation = VariantMath::Interpolation;
    EXPECT_DOUBLE_EQ(VariantMath::mix(Variant::of(0.0), Variant::of(10.0), 0.25F, Interpolation::Linear).getNumber(), 2.5);
    EXPECT_DOUBLE_EQ(VariantMath::mix(Variant::of(0.0), Variant::of(10.0), 0.26F, Interpolation::Integer).getNumber(), 3.0);

    // Angles take the shorter way, so 350 degrees to 10 degrees passes through 0.
    const double from = math::Math::radians(350.0F);
    const double to = math::Math::radians(10.0F);
    EXPECT_NEAR(VariantMath::mix(Variant::of(from), Variant::of(to), 0.5F, Interpolation::Angle).getNumber(), math::Math::radians(360.0F), 1e-4);
    EXPECT_NEAR(VariantMath::distance(Variant::of(from), Variant::of(to), Interpolation::Angle), math::Math::radians(20.0F), 1e-4);

    const math::Vec2 middle = VariantMath::mix(Variant::of(math::Vec2{0.0F, 0.0F}), Variant::of(math::Vec2{4.0F, 8.0F}), 0.5F, Interpolation::Linear).getVec2();
    EXPECT_FLOAT_EQ(middle.x, 2.0F);
    EXPECT_FLOAT_EQ(middle.y, 4.0F);

    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    const math::Color rgb = VariantMath::mix(Variant::of(red), Variant::of(blue), 0.5F, Interpolation::Linear).getColor();
    const math::Color hsv = VariantMath::mix(Variant::of(red), Variant::of(blue), 0.5F, Interpolation::Hsv).getColor();
    EXPECT_FLOAT_EQ(rgb.r, 0.5F);
    EXPECT_NEAR(hsv.r, 1.0F, 1e-4F);
    EXPECT_NEAR(hsv.b, 1.0F, 1e-4F);
    EXPECT_NEAR(hsv.g, 0.0F, 1e-4F);

    // A text types over the start text one character at a time.
    EXPECT_EQ(VariantMath::mix(Variant::of(std::string()), Variant::of(std::string("héllo")), 0.4F, Interpolation::Linear).getString(), "hé");
    EXPECT_EQ(VariantMath::mix(Variant::of(std::string("abcd")), Variant::of(std::string("wxyz")), 0.5F, Interpolation::Linear).getString(), "wxcd");
    EXPECT_FLOAT_EQ(VariantMath::distance(Variant::of(std::string()), Variant::of(std::string("héllo")), Interpolation::Linear), 5.0F);
    EXPECT_EQ(VariantMath::mix(Variant::of(std::string("abc")), Variant::of(std::string("xyz")), std::numeric_limits<float>::quiet_NaN(), Interpolation::Linear).getString(), "abc");

    EXPECT_DOUBLE_EQ(VariantMath::add(Variant::of(2.0), Variant::of(3.0), 2.0F).getNumber(), 8.0);
    EXPECT_FLOAT_EQ(VariantMath::difference(Variant::of(math::Vec2{5.0F, 1.0F}), Variant::of(math::Vec2{2.0F, 1.0F})).getVec2().x, 3.0F);
    EXPECT_EQ(VariantMath::add(Variant::of(math::Color{0.5F, 0.25F, 0.0F, 1.0F}), Variant::of(math::Color{0.25F, 0.25F, 0.5F, -0.5F}), 2.0F).getColor(), (math::Color{1.0F, 0.75F, 1.0F, 0.0F}));
    EXPECT_EQ(VariantMath::difference(Variant::of(blue), Variant::of(red)).getColor(), (math::Color{-1.0F, 0.0F, 1.0F, 0.0F}));
    EXPECT_FLOAT_EQ(VariantMath::distance(Variant::of(math::Vec2{0.0F, 0.0F}), Variant::of(math::Vec2{3.0F, 4.0F}), Interpolation::Linear), 5.0F);
    EXPECT_FLOAT_EQ(VariantMath::distance(Variant::of(red), Variant::of(blue), Interpolation::Linear), 1.0F);
    EXPECT_THROW(static_cast<void>(VariantMath::mix(Variant::of(1.0), Variant::of(math::Vec2{}), 0.5F, Interpolation::Linear)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(VariantMath::add(Variant::of(std::string("a")), Variant::of(std::string("b")))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(VariantMath::difference(Variant::of(std::string("a")), Variant::of(std::string("b")))), std::invalid_argument);

    // The end of a tween is its target exactly, even where subtracting and adding back the start rounds.
    EXPECT_EQ(VariantMath::mix(Variant::of(12.3), Variant::of(-4.56), 1.0F, Interpolation::Linear).getNumber(), -4.56);
    EXPECT_EQ(VariantMath::mix(Variant::of(math::Vec2{12.3F, 12.3F}), Variant::of(math::Vec2{-4.56F, -4.56F}), 1.0F, Interpolation::Linear).getVec2(), (math::Vec2{-4.56F, -4.56F}));
    EXPECT_EQ(VariantMath::mix(Variant::of(math::Color{12.3F, 0.0F, 0.0F, 1.0F}), Variant::of(math::Color{-4.56F, 0.0F, 0.0F, 1.0F}), 1.0F, Interpolation::Linear).getColor().r, -4.56F);
}

TEST(TweenManagerTest, RejectsTimesThatAreNotNumbers) {
    TweenRig rig;
    TweenRig::Box box;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    EXPECT_THROW(tween->setDelay(nan), std::invalid_argument);
    EXPECT_THROW(tween->setRepeatDelay(nan), std::invalid_argument);
    EXPECT_THROW(tween->setTimeScale(nan), std::invalid_argument);
    EXPECT_THROW(tween->seek(nan), std::invalid_argument);
    EXPECT_THROW(PropertyTween{nan}, std::invalid_argument);
    EXPECT_THROW(rig.tweens.setTagTimeScale("world", nan), std::invalid_argument);

    auto timeline = std::make_shared<Timeline>();
    EXPECT_THROW(timeline->insert(nan, rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false)), std::invalid_argument);
    EXPECT_THROW(timeline->insertCall(nan, [] {}), std::invalid_argument);
    EXPECT_THROW(timeline->addLabel("lost", nan), std::invalid_argument);
    EXPECT_THROW(timeline->stagger({rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false)}, nan), std::invalid_argument);
    EXPECT_THROW(timeline->stagger({rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false)}, std::numeric_limits<float>::infinity()), std::invalid_argument);
    EXPECT_EQ(timeline->size(), 0U);
}

TEST(TweenPropertyTest, ResolvesModesWhenItBegins) {
    TweenProperty to = TweenProperty::to(Variant::fromNumber(10.0));
    to.begin(Variant::of(4.0));
    EXPECT_DOUBLE_EQ(to.evaluate(0.5F, 0).getNumber(), 7.0);

    TweenProperty from = TweenProperty::from(Variant::fromNumber(0.0));
    from.begin(Variant::of(8.0));
    EXPECT_DOUBLE_EQ(from.evaluate(0.25F, 0).getNumber(), 2.0);

    TweenProperty by = TweenProperty::by(Variant::fromNumber(5.0));
    by.begin(Variant::of(1.0));
    by.begin(Variant::of(100.0));
    EXPECT_DOUBLE_EQ(by.evaluate(1.0F, 0).getNumber(), 6.0);

    // Incremental loops move the whole range forward by one span per completed loop.
    EXPECT_DOUBLE_EQ(by.evaluate(0.0F, 2).getNumber(), 11.0);
    EXPECT_FLOAT_EQ(by.getDistance(), 5.0F);

    TweenProperty both = TweenProperty::fromTo(Variant::fromNumber(2.0), Variant::fromNumber(4.0));
    both.begin(Variant::of(100.0));
    EXPECT_DOUBLE_EQ(both.evaluate(0.5F, 0).getNumber(), 3.0);
    EXPECT_EQ(both.getMode(), TweenProperty::Mode::FromTo);

    TweenProperty wrong = TweenProperty::to(Variant::of(math::Vec2{}));
    EXPECT_THROW(wrong.begin(Variant::of(1.0)), std::invalid_argument);
}

// A list or a map has no value between two of its own, so a tween of one fails with a sentence that names its kind.
TEST(VariantMathTest, RefusesListsAndMaps) {
    const Variant list = Variant::fromList({Variant::fromNumber(1.0)});
    try {
        static_cast<void>(VariantMath::mix(list, list, 0.5F, VariantMath::Interpolation::Linear));
        FAIL() << "A tween travels between two lists.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "A tween cannot travel between two values of the kind \"list\", which has no value between two of its own. Tween the numbers, vectors, colors, rotations or texts inside it instead.");
    }

    const Variant map = Variant::fromMap({{"x", Variant::fromNumber(1.0)}});
    EXPECT_THROW(static_cast<void>(VariantMath::add(map, map, 1.0F)), std::invalid_argument);
    EXPECT_FALSE(VariantMath::isAnimatable(Variant::Kind::Map));
}

// A `Vec3` travels in a straight line, a rotation turns by slerp along the shorter way at an even speed, and HDR colors keep their light above 1.
TEST(VariantMathTest, MixesVectorsRotationsAndHdrColorsOf3D) {
    using Interpolation = VariantMath::Interpolation;
    const math::Vec3 middle = VariantMath::mix(Variant::of(math::Vec3{0.0F, 2.0F, -4.0F}), Variant::of(math::Vec3{2.0F, 4.0F, 0.0F}), 0.5F, Interpolation::Linear).getVec3();
    EXPECT_EQ(middle, (math::Vec3{1.0F, 3.0F, -2.0F}));
    EXPECT_FLOAT_EQ(VariantMath::distance(Variant::of(math::Vec3{}), Variant::of(math::Vec3{3.0F, 4.0F, 12.0F}), Interpolation::Linear), 13.0F);
    EXPECT_EQ(VariantMath::add(Variant::of(math::Vec3{1.0F, 1.0F, 1.0F}), Variant::of(math::Vec3{0.0F, 2.0F, 0.0F}), 2.0F).getVec3(), (math::Vec3{1.0F, 5.0F, 1.0F}));

    const math::Quat start = math::Quat::identity();
    const math::Quat end = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kHalfPi);
    const math::Quat quarter = VariantMath::mix(Variant::of(start), Variant::of(end), 0.5F, Interpolation::Linear).getQuat();
    EXPECT_TRUE(math::Quat::approximately(quarter, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kHalfPi * 0.5F)));
    EXPECT_NEAR(VariantMath::distance(Variant::of(start), Variant::of(end), Interpolation::Linear), math::Math::kHalfPi, 1e-5F);

    // The same rotation written with the opposite sign is the same turn, so the tween takes the shorter way to it.
    const math::Quat flipped{-end.x, -end.y, -end.z, -end.w};
    EXPECT_NEAR(math::Quat::angleBetween(VariantMath::mix(Variant::of(start), Variant::of(flipped), 0.5F, Interpolation::Linear).getQuat(), quarter), 0.0F, 1e-3F);

    const math::Quat offset = VariantMath::difference(Variant::of(end), Variant::of(start)).getQuat();
    EXPECT_TRUE(math::Quat::approximately(VariantMath::add(Variant::of(start), Variant::of(offset), 2.0F).getQuat(), math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi)));
    EXPECT_EQ(VariantMath::add(Variant::of(end), Variant::of(math::Quat::identity()), 3.0F).getQuat(), end);

    const math::Color glow = VariantMath::mix(Variant::of(math::Color{0.0F, 0.0F, 0.0F, 1.0F}), Variant::of(math::Color{8.0F, 4.0F, 2.0F, 1.0F}), 0.5F, Interpolation::Linear).getColor();
    EXPECT_EQ(glow, (math::Color{4.0F, 2.0F, 1.0F, 1.0F}));
    EXPECT_THROW(static_cast<void>(VariantMath::mix(Variant::of(math::Vec3{}), Variant::of(math::Vec2{}), 0.5F, Interpolation::Linear)), std::invalid_argument);
}

// Every frame of a tween of a `Vec3` or a rotation evaluates without allocating, and an incremental loop turns once more for every loop.
TEST(TweenPropertyTest, EvaluatesVectorsAndRotationsOf3DWithoutAllocating) {
    TweenProperty position = TweenProperty::to(Variant::of(math::Vec3{10.0F, 0.0F, -10.0F}));
    position.begin(Variant::of(math::Vec3{}));
    TweenProperty turn = TweenProperty::by(Variant::of(math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kHalfPi)));
    turn.begin(Variant::of(math::Quat::identity()));

    const test::AllocationTracker tracker;
    math::Vec3 last;
    for (int frame = 0; frame <= 600; ++frame) {
        const float progress = static_cast<float>(frame) / 600.0F;
        last = position.evaluate(progress, 0).getVec3();
        static_cast<void>(turn.evaluate(progress, 0));
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(last, (math::Vec3{10.0F, 0.0F, -10.0F}));
    EXPECT_TRUE(math::Quat::approximately(turn.evaluate(0.0F, 2).getQuat(), math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi)));
    EXPECT_NEAR(turn.getDistance(), math::Math::kHalfPi, 1e-5F);
}

TEST(TweenMotionTest, FollowsShapesAndComesBack) {
    const Variant start = Variant::fromVec2({0.0F, 0.0F});

    const auto jump = TweenMotion::jump(40.0F, 2);
    EXPECT_FLOAT_EQ(jump->evaluate(start, Variant::of(math::Vec2{100.0F, 0.0F}), 0.25F).getVec2().y, -40.0F);
    EXPECT_NEAR(jump->evaluate(start, Variant::of(math::Vec2{100.0F, 0.0F}), 0.5F).getVec2().y, 0.0F, 1e-4F);
    EXPECT_FLOAT_EQ(jump->evaluate(start, Variant::of(math::Vec2{100.0F, 0.0F}), 1.0F).getVec2().x, 100.0F);

    // A straight path moves at constant speed through its corners.
    const auto path = TweenMotion::path({{10.0F, 0.0F}, {10.0F, 30.0F}}, {.curved = false, .closed = false});
    path->prepare(start, Variant::of(math::Vec2{10.0F, 30.0F}));
    EXPECT_FLOAT_EQ(path->getDistance(start, Variant::of(math::Vec2{})), 40.0F);
    EXPECT_EQ(path->evaluate(start, Variant::of(math::Vec2{}), 0.0F).getVec2(), (math::Vec2{0.0F, 0.0F}));
    const math::Vec2 quarter = path->evaluate(start, Variant::of(math::Vec2{}), 0.25F).getVec2();
    EXPECT_NEAR(quarter.x, 10.0F, 1e-3F);
    EXPECT_NEAR(quarter.y, 0.0F, 1e-3F);
    const auto heading = TweenMotion::orientation(path);
    EXPECT_NEAR(heading->evaluate(Variant::of(0.0), Variant::of(0.0), 0.1F).getNumber(), 0.0, 1e-3);
    EXPECT_NEAR(heading->evaluate(Variant::of(0.0), Variant::of(0.0), 0.8F).getNumber(), math::Math::kHalfPi, 1e-3);

    const auto curve = TweenMotion::path({{10.0F, 10.0F}, {20.0F, 0.0F}}, {.curved = true, .closed = true});
    curve->prepare(start, Variant::of(math::Vec2{}));
    EXPECT_NEAR(curve->evaluate(start, Variant::of(math::Vec2{}), 1.0F).getVec2().x, 0.0F, 1e-3F);
    EXPECT_GT(curve->getDistance(start, Variant::of(math::Vec2{})), 40.0F);

    const auto bezier = TweenMotion::bezier({{0.0F, 100.0F}});
    EXPECT_FLOAT_EQ(bezier->evaluate(start, Variant::of(math::Vec2{100.0F, 0.0F}), 0.5F).getVec2().y, 50.0F);
    const auto cubic = TweenMotion::bezier({{0.0F, 100.0F}, {100.0F, 100.0F}});
    EXPECT_FLOAT_EQ(cubic->evaluate(start, Variant::of(math::Vec2{100.0F, 0.0F}), 0.5F).getVec2().y, 75.0F);
    EXPECT_GT(cubic->getDistance(start, Variant::of(math::Vec2{100.0F, 0.0F})), 100.0F);

    // The same shapes move a `Vec3`, whose hops rise toward positive y and whose heading is a rotation, also straight up.
    const Variant ground = Variant::fromVec3({0.0F, 0.0F, 0.0F});
    EXPECT_EQ(TweenMotion::jump(2.0F, 1)->evaluate(ground, Variant::fromVec3({4.0F, 0.0F, -8.0F}), 0.5F).getVec3(), (math::Vec3{2.0F, 2.0F, -4.0F}));
    EXPECT_EQ(TweenMotion::bezier({{0.0F, 0.0F, 8.0F}})->evaluate(ground, Variant::fromVec3({8.0F, 0.0F, 0.0F}), 0.5F).getVec3(), (math::Vec3{2.0F, 0.0F, 4.0F}));
    const auto climb = TweenMotion::path({{0.0F, 0.0F, 10.0F}, {0.0F, 10.0F, 10.0F}}, {.curved = false, .closed = false});
    climb->prepare(ground, Variant::fromVec3({0.0F, 10.0F, 10.0F}));
    EXPECT_FLOAT_EQ(climb->getDistance(ground, ground), 20.0F);
    const Variant still = Variant::fromQuat(math::Quat::identity());
    const auto look = [&climb, &still](float progress) { return TweenMotion::orientation(climb)->evaluate(still, still, progress).getQuat().rotate(math::Vec3::forward()); };
    EXPECT_LT(math::Vec3::distance(look(0.25F), {0.0F, 0.0F, 1.0F}), 1e-3F);
    EXPECT_LT(math::Vec3::distance(look(0.75F), {0.0F, 1.0F, 0.0F}), 1e-3F);
    const Variant reach = Variant::fromVec3({1.0F, 1.0F, 1.0F});
    EXPECT_GT(TweenMotion::shake({.vibrato = 10, .randomness = 0.0F, .seed = 7U})->evaluate(ground, reach, 0.1F).getVec3().getLength(), 0.5F);
    EXPECT_NEAR(TweenMotion::shake({.vibrato = 10, .randomness = 0.0F, .seed = 7U})->evaluate(ground, reach, 1.0F).getVec3().getLength(), 0.0F, 1e-4F);

    // Shakes and punches return to the start, and a seed makes a shake repeatable.
    const auto shake = TweenMotion::shake({.vibrato = 10, .randomness = math::Math::kHalfPi, .seed = 7U});
    const auto sameShake = TweenMotion::shake({.vibrato = 10, .randomness = math::Math::kHalfPi, .seed = 7U});
    const Variant strength = Variant::fromVec2({5.0F, 5.0F});
    EXPECT_FLOAT_EQ(shake->evaluate(start, strength, 0.33F).getVec2().x, sameShake->evaluate(start, strength, 0.33F).getVec2().x);
    EXPECT_GT(shake->evaluate(start, strength, 0.1F).getVec2().getLength(), 0.1F);
    EXPECT_NEAR(shake->evaluate(start, strength, 1.0F).getVec2().getLength(), 0.0F, 1e-4F);
    EXPECT_NEAR(TweenMotion::shake({.vibrato = 4, .randomness = 0.0F, .seed = 1U})->evaluate(Variant::of(10.0), Variant::of(2.0), 1.0F).getNumber(), 10.0, 1e-4);

    const auto punch = TweenMotion::punch({.vibrato = 4, .elasticity = 0.5F});
    EXPECT_GT(punch->evaluate(Variant::of(0.0), Variant::of(10.0), 0.1F).getNumber(), 0.0);
    EXPECT_NEAR(punch->evaluate(Variant::of(0.0), Variant::of(10.0), 1.0F).getNumber(), 0.0, 1e-4);
    EXPECT_FLOAT_EQ(punch->getDistance(Variant::of(0.0), Variant::of(-10.0)), 10.0F);

    const auto blink = TweenMotion::blink(2);
    EXPECT_DOUBLE_EQ(blink->evaluate(Variant::of(1.0), Variant::of(0.0), 0.3F).getNumber(), 0.0);
    EXPECT_DOUBLE_EQ(blink->evaluate(Variant::of(1.0), Variant::of(0.0), 0.6F).getNumber(), 1.0);
    EXPECT_DOUBLE_EQ(blink->evaluate(Variant::of(1.0), Variant::of(0.0), 1.0F).getNumber(), 1.0);

    // The distance a speed-based tween travels is the strength of a shake, one unit per blink, nothing for a heading and the straight line of a jump.
    EXPECT_FLOAT_EQ(shake->getDistance(start, strength), strength.getVec2().getLength());
    EXPECT_FLOAT_EQ(blink->getDistance(Variant::of(1.0), Variant::of(0.0)), 2.0F);
    EXPECT_FLOAT_EQ(heading->getDistance(Variant::of(0.0), Variant::of(0.0)), 0.0F);
    EXPECT_FLOAT_EQ(jump->getDistance(start, Variant::of(math::Vec2{30.0F, 40.0F})), 50.0F);

    EXPECT_THROW(static_cast<void>(TweenMotion::jump(1.0F, 0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(TweenMotion::shake({.vibrato = 0, .randomness = math::Math::kHalfPi, .seed = 1U})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(TweenMotion::punch({.vibrato = 0, .elasticity = 0.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(TweenMotion::blink(0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(TweenMotion::path({}, {.curved = false, .closed = false})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(TweenMotion::bezier({})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(TweenMotion::orientation(jump)), std::invalid_argument);
    EXPECT_THROW(jump->prepare(Variant::of(1.0), Variant::of(2.0)), std::invalid_argument);
}

TEST(TweenManagerTest, PlaysEasedProgressWithDelayAndCallbacks) {
    TweenRig rig;
    TweenRig::Box box;
    std::vector<std::string> log;
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    tween->setDelay(0.5);
    tween->setEase(math::EasingCurve(math::Easing::Type::QuadIn));
    tween->setCallbacks({
        .start = [&] { log.emplace_back("start"); },
        .update = [&](float progress) { log.push_back(std::to_string(static_cast<int>(progress * 100.0F))); },
        .complete = [&] { log.emplace_back("complete"); },
        .cancel = [&] { log.emplace_back("cancel"); },
    });
    bool finished = false;
    tween->finished.connect([&](bool completed) { finished = completed; });

    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 0.0);
    rig.step(0.75);
    EXPECT_DOUBLE_EQ(box.x, 2.5);
    EXPECT_TRUE(tween->isPlaying());
    rig.step(1.0);
    EXPECT_DOUBLE_EQ(box.x, 10.0);
    EXPECT_EQ(log, (std::vector<std::string>{"start", "25", "100", "complete"}));
    EXPECT_TRUE(finished);
    EXPECT_FALSE(tween->isActive());
    EXPECT_EQ(rig.tweens.size(), 0U);
    EXPECT_THROW(rig.tweens.add(tween), std::logic_error);
    EXPECT_THROW(rig.tweens.add(nullptr), std::invalid_argument);
    EXPECT_THROW(PropertyTween(0.0F), std::invalid_argument);
    EXPECT_THROW(tween->addTrack(nullptr), std::invalid_argument);
    EXPECT_THROW(PropertyTrack(box.lifetime.getLifetime(), {"x"}, {}, [](const Variant&) { return true; }, TweenProperty::to(Variant::fromNumber(1.0))), std::invalid_argument);
    EXPECT_THROW(PropertyTrack(Lifetime(), {"x"}, [] { return Variant::fromNumber(0.0); }, [](const Variant&) { return true; }, TweenProperty::to(Variant::fromNumber(1.0))), std::invalid_argument);
    EXPECT_FLOAT_EQ(tween->getEase().apply(0.5F), 0.25F);
}

TEST(TweenManagerTest, ShortensOrSkipsTweensUnderReducedMotion) {
    TweenRig rig;
    TweenRig::Box kept;
    TweenRig::Box shortened;
    TweenRig::Box skipped;
    TweenRig::Box forever;
    rig.tweenX(kept, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    rig.tweenX(shortened, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)))->setMotionReduction(MotionReduction::Shorten);
    bool completed = false;
    auto skipping = rig.tweenX(skipped, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    skipping->setMotionReduction(MotionReduction::Skip);
    skipping->setCallbacks({.complete = [&completed] { completed = true; }});
    auto looping = rig.tweenX(forever, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    looping->setRepeatCount(-1);
    looping->setMotionReduction(MotionReduction::Skip);

    // Without reduced motion every tween plays as it is.
    rig.step(0.125);
    EXPECT_DOUBLE_EQ(shortened.x, 1.25);
    EXPECT_DOUBLE_EQ(skipped.x, 1.25);

    rig.tweens.setReducedMotion(true);
    rig.step(0.125);
    EXPECT_DOUBLE_EQ(kept.x, 2.5);
    EXPECT_DOUBLE_EQ(shortened.x, 6.25);
    EXPECT_DOUBLE_EQ(skipped.x, 10.0);
    EXPECT_TRUE(completed);
    EXPECT_FALSE(skipping->isActive());

    // A tween that repeats forever holds still until the system no longer asks for reduced motion.
    EXPECT_DOUBLE_EQ(forever.x, 1.25);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(forever.x, 1.25);
    rig.tweens.setReducedMotion(false);
    rig.step(0.125);
    EXPECT_DOUBLE_EQ(forever.x, 2.5);
}

TEST(TweenManagerTest, RepeatsWithEveryLoopMode) {
    TweenRig rig;
    TweenRig::Box restart;
    TweenRig::Box turning;
    TweenRig::Box incremental;
    std::vector<int> loops;
    auto first = rig.tweenX(restart, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    first->setRepeatCount(2);
    first->setRepeatDelay(0.5F);
    first->getCallbacks().loop = [&](int loop) { loops.push_back(loop); };
    auto second = rig.tweenX(turning, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    second->setRepeatCount(1);
    second->setLoopMode(tweens::LoopMode::PingPong);
    auto third = rig.tweenX(incremental, 1.0F, TweenProperty::by(Variant::fromNumber(10.0)));
    third->setRepeatCount(-1);
    third->setLoopMode(tweens::LoopMode::Incremental);
    EXPECT_TRUE(std::isinf(third->getTotalDuration()));
    EXPECT_DOUBLE_EQ(first->getTotalDuration(), 4.0);

    rig.step(1.25);
    EXPECT_DOUBLE_EQ(restart.x, 10.0);
    EXPECT_DOUBLE_EQ(turning.x, 7.5);
    EXPECT_DOUBLE_EQ(incremental.x, 12.5);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(restart.x, 2.5);
    EXPECT_DOUBLE_EQ(turning.x, 2.5);
    EXPECT_DOUBLE_EQ(incremental.x, 17.5);
    EXPECT_EQ(loops, std::vector<int>{1});
    EXPECT_NEAR(third->getProgress(), 0.75F, 1e-5F);

    rig.step(10.0);
    EXPECT_DOUBLE_EQ(restart.x, 10.0);
    EXPECT_DOUBLE_EQ(turning.x, 0.0);
    EXPECT_EQ(loops, (std::vector<int>{1, 2}));
    EXPECT_FALSE(first->isActive());
    EXPECT_TRUE(third->isPlaying());
    third->complete();
    EXPECT_TRUE(third->isActive());

    // Seeking a tween that repeats forever moves within its current loop, the twelfth one after 11.75 seconds.
    EXPECT_NEAR(incremental.x, 117.5, 1e-4);
    third->seek(0.25F);
    EXPECT_NEAR(incremental.x, 112.5, 1e-4);
    EXPECT_DOUBLE_EQ(third->getTime(), 11.25);
}

// A tween that repeats forever moves by every frame after days of play, and a step across countless loops reports only its last loops.
TEST(TweenManagerTest, RepeatsForeverWithoutLosingSteps) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 0.1F, TweenProperty::to(Variant::fromNumber(1.0)));
    tween->setRepeatCount(-1);
    int loops = 0;
    tween->getCallbacks().loop = [&loops](int) { ++loops; };
    rig.step(100.0);
    EXPECT_EQ(loops, 256);

    for (int step = 0; step < 12 * 864; ++step) {
        rig.step(100.0);
    }

    const float before = tween->getProgress();
    rig.step(0.01);
    EXPECT_NEAR(std::fmod(tween->getProgress() - before + 1.0F, 1.0F), 0.1F, 1e-3F);
}

// A seek reaches the same place of a loop months into a tween as in its first one.
TEST(TweenManagerTest, SeeksToAPlaceOfALoopMonthsAhead) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    tween->setRepeatCount(10'000'000);
    tween->seek(8'388'608.25);
    EXPECT_DOUBLE_EQ(box.x, 2.5);
    EXPECT_EQ(tween->getTime(), 8'388'608.25);
}

// The length of many loops is more than 32 bits hold, and the last loop still ends on the value of the tween.
TEST(TweenManagerTest, EndsOnItsValueAfterManyLoops) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 0.1F, TweenProperty::to(Variant::fromNumber(100.0)));
    tween->setRepeatCount(99'999);
    tween->complete();
    EXPECT_EQ(box.x, 100.0);
}

// A delay of a day at the frames of a display of 60 hertz: the frames before the last minute count as one, and the tween starts in the frame that ends the day.
TEST(TweenManagerTest, WaitsADelayOfADayToTheFrame) {
    TweenManager tweens;
    FrameClock clock{TweenRig::kFixedStep, 86'400.0, FrameClock::kMaxFixedSteps};
    TweenRig::Box box;
    auto tween = std::make_shared<PropertyTween>(1.0F);
    tween->addTrack(TweenRig::numberTrack(box, TweenProperty::to(Variant::fromNumber(60.0))));
    tween->setDelay(86'400.0);
    tween->setTimeSource(Tween::TimeSource::Unscaled);
    tweens.add(tween);
    // clang-format off
    const auto step = [&](double seconds) {
        clock.advance(seconds);
        tweens.update(clock);
    };
    // clang-format on

    for (int frame = 0; frame < 3600; ++frame) {
        step(TweenRig::kFixedStep);
    }

    step(86'400.0 - 60.0 - TweenRig::kFixedStep / 2.0);
    EXPECT_EQ(box.x, 0.0);
    step(TweenRig::kFixedStep);
    EXPECT_NEAR(box.x, 0.5, 0.01);
}

// A tween that repeats as often as an int holds reports its last loop, the largest int, and ends where the last loop of a ping-pong ends.
TEST(TweenManagerTest, RepeatsAsOftenAsAnIntHolds) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    tween->setRepeatCount(std::numeric_limits<int>::max());
    tween->setLoopMode(tweens::LoopMode::PingPong);
    std::vector<int> loops;
    tween->getCallbacks().loop = [&loops](int loop) { loops.push_back(loop); };
    EXPECT_EQ(tween->getTotalDuration(), 2147483648.0);

    tween->complete();
    ASSERT_EQ(loops.size(), 256U);
    EXPECT_EQ(loops.back(), std::numeric_limits<int>::max());
    EXPECT_DOUBLE_EQ(box.x, 0.0);
}

TEST(TweenManagerTest, ControlsPlayback) {
    TweenRig rig;
    TweenRig::Box box;
    int completions = 0;
    auto tween = rig.tweenX(box, 2.0F, TweenProperty::to(Variant::fromNumber(20.0)));
    tween->setAutoRemove(false);
    tween->getCallbacks().complete = [&] { ++completions; };
    std::vector<bool> finished;
    tween->finished.connect([&](bool completed) { finished.push_back(completed); });

    rig.step(0.5);
    tween->pause();
    rig.step(5.0);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    EXPECT_FALSE(tween->isPlaying());
    tween->resume();
    tween->setTimeScale(2.0F);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, 15.0);

    tween->seek(0.5F);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    tween->setProgress(0.75F);
    EXPECT_DOUBLE_EQ(box.x, 15.0);
    EXPECT_DOUBLE_EQ(tween->getTime(), 1.5);

    // Reversing plays back to the start, where the reversed tween completes.
    tween->reverse();
    EXPECT_TRUE(tween->isReversed());
    rig.step(1.0);
    EXPECT_DOUBLE_EQ(box.x, 0.0);
    EXPECT_TRUE(tween->isCompleted());
    EXPECT_EQ(completions, 1);

    tween->play();
    tween->setTimeScale(1.0F);
    rig.step(3.0);
    EXPECT_DOUBLE_EQ(box.x, 20.0);
    EXPECT_EQ(completions, 2);
    EXPECT_TRUE(tween->isActive());

    tween->restart();
    EXPECT_DOUBLE_EQ(box.x, 0.0);
    tween->complete({.callbacks = false});
    EXPECT_DOUBLE_EQ(box.x, 20.0);
    EXPECT_EQ(completions, 2);
    tween->cancel();
    EXPECT_EQ(finished, (std::vector<bool>{true, true, true, false}));
    tween->cancel();
    EXPECT_EQ(rig.tweens.size(), 0U);

    // A cancelled tween never moves its target again.
    tween->restart();
    tween->seek(0.5F);
    EXPECT_DOUBLE_EQ(box.x, 20.0);
    EXPECT_FALSE(tween->isActive());
}

TEST(TweenManagerTest, CallbacksThatCancelTheTweenStopItWhereItIs) {
    TweenRig rig;

    // A loop callback that cancels the tween leaves the target where the loop ended, without rewinding it for the next loop.
    TweenRig::Box looping;
    auto tween = rig.tweenX(looping, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    tween->setRepeatCount(2);
    tween->getCallbacks().loop = [&tween](int) { tween->cancel(); };

    // A call at the end of a loop of a timeline that cancels the timeline stops it there, before the next loop begins.
    TweenRig::Box timed;
    int loops = 0;
    auto timeline = std::make_shared<Timeline>();
    timeline->append(rig.tweenX(timed, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    timeline->appendCall([&timeline] { timeline->cancel(); });
    timeline->setRepeatCount(2);
    timeline->getCallbacks().loop = [&loops](int) { ++loops; };
    rig.tweens.add(timeline);

    // A complete callback that cancels the tween ends it without a word of a cancellation, since the tween completed.
    TweenRig::Box finishing;
    int cancels = 0;
    auto completing = rig.tweenX(finishing, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    completing->getCallbacks().complete = [&completing] { completing->cancel(); };
    completing->getCallbacks().cancel = [&cancels] { ++cancels; };

    // A loop callback that lets the target go stops the tween before it rewinds the target for the next loop.
    TweenRig::Box abandoned;
    auto releasing = std::make_shared<PropertyTween>(1.0F);
    releasing->addTrack(TweenRig::numberTrack(abandoned, TweenProperty::to(Variant::fromNumber(10.0))));
    releasing->setRepeatCount(2);
    releasing->getCallbacks().loop = [&abandoned](int) { abandoned.lifetime.end(); };
    rig.tweens.add(releasing);

    rig.step(1.5);
    EXPECT_DOUBLE_EQ(looping.x, 10.0);
    EXPECT_FALSE(tween->isActive());
    EXPECT_DOUBLE_EQ(abandoned.x, 10.0);
    EXPECT_FALSE(releasing->isActive());
    EXPECT_DOUBLE_EQ(timed.x, 10.0);
    EXPECT_EQ(loops, 0);
    EXPECT_FALSE(timeline->isActive());
    EXPECT_DOUBLE_EQ(finishing.x, 10.0);
    EXPECT_EQ(cancels, 0);
    EXPECT_FALSE(completing->isActive());
    EXPECT_EQ(rig.tweens.size(), 0U);
}

// The cancel callback tells of a tween that ends before it completes, so neither a tween that stands at its end nor the tweens of a timeline that completed run theirs.
TEST(TweenManagerTest, RunsTheCancelCallbackOnlyBeforeTheTweenCompletes) {
    TweenRig rig;
    TweenRig::Box box;
    TweenRig::Box inner;
    int cancels = 0;
    const auto count = [&cancels] { ++cancels; };
    auto staying = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    staying->setAutoRemove(false);
    staying->getCallbacks().cancel = count;
    auto replayed = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    replayed->setAutoRemove(false);
    replayed->getCallbacks().cancel = count;

    // The tween of the timeline stands at its start when the timeline completes there.
    auto held = rig.tweenX(inner, 0.5F, TweenProperty::to(Variant::fromNumber(5.0)), false);
    held->getCallbacks().cancel = count;
    auto timeline = std::make_shared<Timeline>();
    timeline->append(held);
    timeline->setLoopMode(tweens::LoopMode::PingPong);
    timeline->setRepeatCount(1);
    rig.tweens.add(timeline);

    rig.step(1.0);
    EXPECT_FALSE(timeline->isActive());
    EXPECT_FALSE(held->isActive());
    EXPECT_DOUBLE_EQ(inner.x, 0.0);
    staying->cancel();
    EXPECT_FALSE(staying->isActive());
    EXPECT_EQ(cancels, 0);

    replayed->restart();
    rig.step(0.5);
    replayed->cancel();
    EXPECT_EQ(cancels, 1);
}

// A tween that ended keeps nothing of what it animated while something still holds the tween, also when one of its tracks ends it in the middle of a frame.
TEST(TweenManagerTest, LetsGoOfTheTracksOfAnEndedTween) {
    TweenRig rig;
    TweenRig::Box box;
    std::shared_ptr<PropertyTween> tween;
    const auto held = std::make_shared<double>(0.0);
    // clang-format off
    const auto makeTrack = [&](std::string name, bool ends) {
        return std::make_unique<PropertyTrack>(box.lifetime.getLifetime(), std::vector<std::string>{std::move(name)}, [held] { return Variant::fromNumber(*held); }, [held, ends, &tween](const Variant& value) {
            *held = value.getNumber();
            if (ends && *held > 0.0) {
                tween->cancel();
            }

            return true;
        }, TweenProperty::to(Variant::fromNumber(10.0)));
    };
    // clang-format on
    tween = std::make_shared<PropertyTween>(1.0F);
    tween->addTrack(makeTrack("x", false));
    rig.tweens.add(tween);
    rig.step(0.5);
    EXPECT_GT(held.use_count(), 1);
    rig.step(0.6);
    EXPECT_FALSE(tween->isActive());
    EXPECT_EQ(held.use_count(), 1);
    EXPECT_DOUBLE_EQ(*held, 10.0);

    *held = 0.0;
    tween = std::make_shared<PropertyTween>(1.0F);
    tween->addTrack(makeTrack("x", true));
    tween->addTrack(makeTrack("y", false));
    rig.tweens.add(tween);
    rig.step(0.5);
    EXPECT_FALSE(tween->isActive());
    EXPECT_EQ(held.use_count(), 1);
}

// The finished signal fires and the tween ends even when its cancel callback fails, so nothing waits for it forever.
TEST(TweenManagerTest, EndsEvenWhenTheCancelCallbackFails) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    tween->getCallbacks().cancel = [] { throw std::runtime_error("the cancel callback failed"); };
    std::vector<bool> finished;
    tween->finished.connect([&finished](bool completed) { finished.push_back(completed); });
    rig.step(0.5);

    EXPECT_THROW(tween->cancel(), std::runtime_error);
    EXPECT_EQ(finished, std::vector<bool>{false});
    EXPECT_FALSE(tween->isActive());
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    EXPECT_EQ(rig.tweens.size(), 0U);
}

// A tween of a project runs in the manager like the tweens of the engine, and cancels by target and overwrites leave it alone, since it animates no target the engine knows.
TEST(TweenManagerTest, PlaysTweensThatProjectsDefine) {
    // A tween of two seconds that only remembers where it played to, the way a project extends the engine with its own kind of tween.
    class PlayheadTween final : public Tween {
      public:
        [[nodiscard]] float getDuration() const noexcept override {
            return 2.0F;
        }

        float playhead = 0.0F;

      protected:
        void renderLoop(float loopTime, float, int, bool) override {
            playhead = loopTime;
        }
    };

    TweenRig rig;
    TweenRig::Box box;
    auto custom = std::make_shared<PlayheadTween>();
    std::vector<float> progress;
    custom->getCallbacks().update = [&progress](float value) { progress.push_back(value); };
    rig.tweens.add(custom);
    rig.step(0.5);

    rig.tweens.cancelTarget(box.lifetime.getLifetime());
    rig.tweens.overwrite(*rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false));
    rig.step(0.5);
    EXPECT_TRUE(custom->isActive());
    EXPECT_FLOAT_EQ(custom->playhead, 1.0F);
    EXPECT_EQ(progress, (std::vector<float>{0.25F, 0.5F}));
}

TEST(TweenManagerTest, CancellingBeforeTheEndReportsNoCompletion) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)));
    bool completed = true;
    tween->finished.connect([&](bool value) { completed = value; });
    rig.step(0.5);
    Connection connection = tween->getConnection();
    EXPECT_TRUE(connection.isConnected());
    connection.setBlocked(true);
    EXPECT_TRUE(tween->isPaused());
    EXPECT_TRUE(connection.isBlocked());
    connection.disconnect();
    EXPECT_FALSE(completed);
    EXPECT_FALSE(connection.isConnected());
}

TEST(TweenManagerTest, RunsByProcessModeTimeKindAndGroup) {
    TweenRig rig;
    TweenRig::Box pausable;
    TweenRig::Box menu;
    TweenRig::Box unscaled;
    TweenRig::Box fixed;
    TweenRig::Box grouped;
    rig.tweenX(pausable, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)));
    rig.tweenX(menu, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)))->setProcessMode(ProcessMode::WhenPaused);
    auto real = rig.tweenX(unscaled, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false);
    real->setTimeSource(Tween::TimeSource::Unscaled);
    real->setProcessMode(ProcessMode::Always);
    rig.tweens.add(real);
    auto physics = rig.tweenX(fixed, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false);
    physics->setTimeSource(Tween::TimeSource::FixedStep);
    rig.tweens.add(physics);
    auto tagged = rig.tweenX(grouped, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false);
    tagged->setTag("world");
    rig.tweens.add(tagged);
    EXPECT_THROW(tagged->setTag("other"), std::logic_error);
    rig.tweens.setTagTimeScale("world", 0.5F);
    EXPECT_FLOAT_EQ(rig.tweens.getTagTimeScale("world"), 0.5F);
    EXPECT_FLOAT_EQ(rig.tweens.getTagTimeScale("missing"), 1.0F);

    rig.clock.setPaused(true);
    rig.clock.setTimeScale(0.5);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(pausable.x, 0.0);
    EXPECT_DOUBLE_EQ(menu.x, 0.25);
    EXPECT_DOUBLE_EQ(unscaled.x, 0.5);

    rig.clock.setPaused(false);
    rig.clock.setTimeScale(1.0);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(pausable.x, 0.5);
    EXPECT_DOUBLE_EQ(menu.x, 0.25);
    EXPECT_DOUBLE_EQ(grouped.x, 0.25);
    EXPECT_DOUBLE_EQ(fixed.x, 0.0);
    rig.tweens.fixedUpdate(rig.clock);
    EXPECT_NEAR(fixed.x, 1.0 / 60.0, 1e-6);
    EXPECT_THROW(rig.tweens.setTagTimeScale("world", -1.0F), std::invalid_argument);
}

// A tag keeps its time scale for the tweens that come later, while the tags that only tweens used leave no trace once those tweens end.
TEST(TweenManagerTest, ForgetsTagsThatNoTweenUses) {
    TweenRig rig;
    TweenRig::Box box;
    rig.tweens.setTagTimeScale("slow", 0.5F);
    // clang-format off
    const auto playTagged = [&rig, &box](const std::string& tag) {
        auto tween = rig.tweenX(box, 0.1F, TweenProperty::to(Variant::fromNumber(1.0)), false);
        tween->setTag(tag);
        rig.tweens.add(tween);
        rig.step(0.2);
    };
    // clang-format on

    for (int index = 0; index < 4; ++index) {
        playTagged("a tag long enough to leave the buffer of a short text " + std::to_string(index));
    }

    const test::AllocationTracker tracker;
    for (int index = 4; index < 4000; ++index) {
        playTagged("a tag long enough to leave the buffer of a short text " + std::to_string(index));
    }

    EXPECT_LT(tracker.getLargest(), 4096U);
    EXPECT_FLOAT_EQ(rig.tweens.getTagTimeScale("slow"), 0.5F);

    box.x = 0.0;
    auto slow = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false);
    slow->setTag("slow");
    rig.tweens.add(slow);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, 0.25);
}

TEST(TweenManagerTest, InheritingTweensFollowTheModeOfTheirParent) {
    TweenRig rig;
    TweenRig::Box box;
    ProcessMode parent = ProcessMode::Pausable;
    const auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)));
    tween->setParentMode([&parent] { return parent; });
    EXPECT_EQ(tween->resolveProcessMode(), ProcessMode::Pausable);

    rig.clock.setPaused(true);
    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 0.0);

    parent = ProcessMode::Always;
    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 0.25);

    tween->setProcessMode(ProcessMode::Disabled);
    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 0.25);
    EXPECT_EQ(tween->resolveProcessMode(), ProcessMode::Disabled);
}

TEST(TweenManagerTest, ActsOnTagsTargetsAndOverwrites) {
    TweenRig rig;
    TweenRig::Box first;
    TweenRig::Box second;
    auto a = rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false);
    a->setTag("ui");
    rig.tweens.add(a);
    auto b = rig.tweenX(second, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false);
    b->setTag("ui");
    rig.tweens.add(b);

    rig.tweens.pauseTag("ui", true);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(first.x, 0.0);
    rig.tweens.pauseTag("ui", false);
    rig.tweens.completeTag("ui");
    EXPECT_DOUBLE_EQ(first.x, 10.0);
    EXPECT_DOUBLE_EQ(second.x, 10.0);
    EXPECT_EQ(rig.tweens.size(), 0U);

    auto old = rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(0.0)));
    auto other = rig.tweenX(second, 1.0F, TweenProperty::to(Variant::fromNumber(0.0)));
    auto newer = rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(50.0)), false);
    rig.tweens.overwrite(*newer);
    rig.tweens.add(newer);
    EXPECT_FALSE(old->isActive());
    EXPECT_TRUE(other->isActive());

    rig.tweens.cancelTarget(second.lifetime.getLifetime());
    EXPECT_FALSE(other->isActive());
    auto hud = rig.tweenX(second, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false);
    hud->setTag("hud");
    rig.tweens.add(hud);
    rig.tweens.cancelTag("missing");
    EXPECT_TRUE(hud->isActive());
    rig.tweens.cancelTag("hud");
    EXPECT_FALSE(hud->isActive());
    EXPECT_TRUE(newer->isActive());
    rig.tweens.cancelAll();
    EXPECT_FALSE(newer->isActive());
}

TEST(TweenManagerTest, StopsWhenTheTargetDies) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = std::make_shared<PropertyTween>(1.0F);
    tween->addTrack(TweenRig::numberTrack(box, TweenProperty::to(Variant::fromNumber(10.0))));
    rig.tweens.add(tween);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    box.lifetime.end();
    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    EXPECT_FALSE(tween->isActive());
    EXPECT_THROW(tween->addTrack(TweenRig::numberTrack(box, TweenProperty::to(Variant::fromNumber(1.0)))), std::logic_error);
}

TEST(TweenManagerTest, CancelsARootTweenWhoseOwnerEnded) {
    TweenRig rig;
    TweenRig::Box box;
    LifetimeSource owner;
    int cancels = 0;
    const std::shared_ptr<PropertyTween> tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    tween->setOwner(owner.getLifetime());
    tween->getCallbacks().cancel = [&cancels] { ++cancels; };
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, 5.0);

    // A paused tween ends with its owner too.
    tween->pause();
    owner.end();
    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    EXPECT_FALSE(tween->isActive());
    EXPECT_EQ(cancels, 1);
    EXPECT_EQ(rig.tweens.size(), 0U);
}

TEST(TweenManagerTest, SpeedBasedTweensFindTheirDuration) {
    TweenRig rig;
    TweenRig::Box box;
    box.x = 10.0;
    auto tween = std::make_shared<PropertyTween>(20.0F, PropertyTween::Options{.speedBased = true});
    tween->addTrack(TweenRig::numberTrack(box, TweenProperty::to(Variant::fromNumber(50.0))));
    rig.tweens.add(tween);
    rig.step(1.0);
    EXPECT_FLOAT_EQ(tween->getDuration(), 2.0F);
    EXPECT_DOUBLE_EQ(box.x, 30.0);
}

TEST(TweenManagerTest, CallbacksMayChangeTweensWhileUpdating) {
    TweenRig rig;
    TweenRig::Box box;
    TweenRig::Box other;
    std::shared_ptr<PropertyTween> added;
    auto tween = rig.tweenX(box, 0.5F, TweenProperty::to(Variant::fromNumber(1.0)));
    auto victim = rig.tweenX(other, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)));
    // clang-format off
    tween->getCallbacks().update = [&](float) {
        victim->cancel();

        if (!added) {
            added = rig.tweenX(other, 1.0F, TweenProperty::to(Variant::fromNumber(-1.0)));
        }
    };
    // clang-format on

    rig.step(0.25);
    EXPECT_FALSE(victim->isActive());
    EXPECT_DOUBLE_EQ(other.x, 0.0);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(other.x, -0.5);

    auto self = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(5.0)));
    self->getCallbacks().start = [&] { self->cancel(); };
    rig.step(0.5);
    EXPECT_FALSE(self->isActive());

    // A tween that a callback moves into a timeline leaves the manager before the update reaches it.
    TweenRig::Box moved;
    auto taker = std::make_shared<Timeline>();
    auto trigger = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(5.0)));
    auto runner = rig.tweenX(moved, 1.0F, TweenProperty::to(Variant::fromNumber(5.0)));
    trigger->getCallbacks().start = [&] { taker->append(runner); };
    rig.step(0.5);
    EXPECT_EQ(taker->size(), 1U);
    EXPECT_DOUBLE_EQ(moved.x, 0.0);
    EXPECT_EQ(rig.tweens.size(), 1U);
    EXPECT_FLOAT_EQ(taker->getDuration(), 1.0F);

    // Clearing drops tweens without running their callbacks.
    int calls = 0;
    rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(5.0)))->getCallbacks().cancel = [&] { ++calls; };
    rig.tweens.clear();
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(rig.tweens.size(), 0U);
}

TEST(TimelineTest, PlacesStepsJoinsInsertsAndLabels) {
    TweenRig rig;
    TweenRig::Box first;
    TweenRig::Box second;
    std::vector<std::string> log;
    auto timeline = std::make_shared<Timeline>();
    timeline->append(rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    timeline->join(rig.tweenX(second, 0.5F, TweenProperty::to(Variant::fromNumber(5.0)), false));
    timeline->appendCall([&] { log.push_back("call " + std::to_string(static_cast<int>(first.x))); });
    timeline->addLabel("pause");
    timeline->appendInterval(0.5F);
    timeline->append(rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(0.0)), false));
    timeline->insertCall(0.25F, [&] { log.emplace_back("early"); });
    timeline->insert("pause", rig.tweenX(second, 0.5F, TweenProperty::to(Variant::fromNumber(-5.0)), false));
    timeline->getCallbacks().step = [&](int step) { log.push_back("step " + std::to_string(step)); };
    EXPECT_FLOAT_EQ(timeline->getDuration(), 2.5F);
    EXPECT_FLOAT_EQ(timeline->getLabelTime("pause"), 1.0F);
    EXPECT_EQ(timeline->size(), 7U);
    rig.tweens.add(timeline);

    rig.step(0.5);
    EXPECT_DOUBLE_EQ(first.x, 5.0);
    EXPECT_DOUBLE_EQ(second.x, 5.0);
    rig.step(0.75);
    EXPECT_DOUBLE_EQ(first.x, 10.0);
    EXPECT_DOUBLE_EQ(second.x, 0.0);
    rig.step(0.75);
    EXPECT_DOUBLE_EQ(first.x, 5.0);
    rig.step(1.0);
    EXPECT_DOUBLE_EQ(first.x, 0.0);
    EXPECT_EQ(log, (std::vector<std::string>{"early", "call 10", "step 0", "step 1", "step 2", "step 3"}));
    EXPECT_FALSE(timeline->isActive());
    EXPECT_THROW(static_cast<void>(timeline->getLabelTime("missing")), std::invalid_argument);
}

// The places of tweens of these lengths round so the last one starts a little late for its length, and it still ends where it should and says so.
TEST(TimelineTest, EndsItsLastTweenExactlyWhateverTheLengthsRoundTo) {
    TweenRig rig;
    TweenRig::Box box;
    auto timeline = std::make_shared<Timeline>();
    timeline->appendInterval(0.05F);
    timeline->appendInterval(0.2F);
    auto last = rig.tweenX(box, 0.1F, TweenProperty::to(Variant::fromNumber(100.0)), false);
    int completions = 0;
    last->getCallbacks().complete = [&completions] { ++completions; };
    timeline->append(last);
    rig.tweens.add(timeline);

    rig.step(1.0);
    EXPECT_EQ(completions, 1);
    EXPECT_EQ(box.x, 100.0);
}

// A frame that passes several items plays them by their times and not in the order the app placed them.
TEST(TimelineTest, PlaysItemsPlacedOutOfOrderByTheirTimes) {
    TweenRig rig;
    TweenRig::Box box;
    std::vector<std::string> log;
    auto timeline = std::make_shared<Timeline>();
    timeline->insert(1.0F, rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(20.0)), false));
    timeline->insert(0.0F, rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    timeline->insertCall(1.5F, [&log] { log.emplace_back("late"); });
    timeline->insertCall(0.5F, [&log] { log.emplace_back("early"); });
    rig.tweens.add(timeline);

    rig.step(3.0);
    EXPECT_DOUBLE_EQ(box.x, 20.0);
    EXPECT_EQ(log, (std::vector<std::string>{"early", "late"}));
}

TEST(TimelineTest, SeeksAndReversesEverythingInside) {
    TweenRig rig;
    TweenRig::Box box;
    std::vector<std::string> calls;
    auto timeline = std::make_shared<Timeline>();
    timeline->append(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    timeline->appendCall([&] { calls.emplace_back("middle"); });
    timeline->append(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(20.0)), false));
    timeline->addLabel("end");
    timeline->setAutoRemove(false);
    rig.tweens.add(timeline);

    timeline->seek(1.5F);
    EXPECT_DOUBLE_EQ(box.x, 15.0);
    EXPECT_TRUE(calls.empty());
    timeline->seek(0.5F);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    timeline->seekLabel("end");
    EXPECT_DOUBLE_EQ(box.x, 20.0);

    timeline->reverse();
    rig.step(0.75);
    EXPECT_DOUBLE_EQ(box.x, 12.5);
    EXPECT_TRUE(calls.empty());
    rig.step(2.0);
    EXPECT_EQ(calls, std::vector<std::string>{"middle"});
    EXPECT_DOUBLE_EQ(box.x, 0.0);
    EXPECT_TRUE(timeline->isCompleted());
}

TEST(TimelineTest, RepeatsNestsAndStaggers) {
    TweenRig rig;
    TweenRig::Box outer;
    std::vector<TweenRig::Box> boxes(3);
    int calls = 0;
    auto inner = std::make_shared<Timeline>();
    inner->appendCall([&] { ++calls; });
    inner->append(rig.tweenX(outer, 1.0F, TweenProperty::fromTo(Variant::fromNumber(0.0), Variant::fromNumber(10.0)), false));
    auto timeline = std::make_shared<Timeline>();
    timeline->append(inner);
    timeline->setRepeatCount(2);
    rig.tweens.add(timeline);

    rig.step(0.5);
    EXPECT_DOUBLE_EQ(outer.x, 5.0);
    rig.step(1.0);
    EXPECT_DOUBLE_EQ(outer.x, 5.0);
    rig.step(5.0);
    EXPECT_DOUBLE_EQ(outer.x, 10.0);
    EXPECT_EQ(calls, 3);

    std::vector<std::shared_ptr<Tween>> tweens;
    for (TweenRig::Box& box : boxes) {
        tweens.push_back(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false));
    }

    auto staggered = std::make_shared<Timeline>();
    staggered->stagger(tweens, 0.5F, Timeline::StaggerOrigin::Center);
    rig.tweens.add(staggered);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(boxes[1].x, 0.5);
    EXPECT_DOUBLE_EQ(boxes[0].x, 0.0);
    EXPECT_DOUBLE_EQ(boxes[2].x, 0.0);
    EXPECT_FLOAT_EQ(staggered->getDuration(), 1.5F);

    auto ends = std::make_shared<Timeline>();
    ends->stagger({rig.tweenX(boxes[0], 1.0F, TweenProperty::to(Variant::fromNumber(2.0)), false), rig.tweenX(boxes[1], 1.0F, TweenProperty::to(Variant::fromNumber(2.0)), false)}, 1.0F, Timeline::StaggerOrigin::End);
    EXPECT_FLOAT_EQ(ends->getDuration(), 2.0F);
    EXPECT_THROW(ends->stagger({}, 1.0F), std::invalid_argument);
}

TEST(TimelineTest, RejectsInvalidChildrenAndCancelsTheirTweens) {
    TweenRig rig;
    TweenRig::Box box;
    auto timeline = std::make_shared<Timeline>();
    auto started = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)));
    rig.step(0.1);
    EXPECT_THROW(timeline->append(started), std::logic_error);
    EXPECT_THROW(timeline->append(timeline), std::logic_error);
    EXPECT_THROW(timeline->append(nullptr), std::invalid_argument);
    EXPECT_THROW(timeline->appendCall({}), std::invalid_argument);
    EXPECT_THROW(timeline->addLabel(""), std::invalid_argument);
    auto speed = std::make_shared<PropertyTween>(10.0F, PropertyTween::Options{.speedBased = true});
    EXPECT_THROW(timeline->append(speed), std::logic_error);

    // A tween playing in the manager moves into the timeline that takes it.
    auto moved = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(2.0)));
    auto cancelled = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(3.0)), false);
    timeline->append(moved).append(cancelled);
    EXPECT_EQ(rig.tweens.size(), 1U);
    int cancels = 0;
    moved->getCallbacks().cancel = [&] { ++cancels; };
    cancelled->getCallbacks().cancel = [&] { ++cancels; };
    cancelled->cancel();
    EXPECT_EQ(timeline->size(), 1U);
    EXPECT_FLOAT_EQ(timeline->getDuration(), 1.0F);

    rig.tweens.add(timeline);
    rig.tweens.cancelTarget(box.lifetime.getLifetime());
    EXPECT_EQ(cancels, 2);
    EXPECT_TRUE(timeline->isActive());
    timeline->cancel();
    EXPECT_EQ(timeline->size(), 0U);
}

TEST(TimelineTest, AStaggerThatFailsLeavesItsTweensWhereTheyWere) {
    TweenRig rig;
    TweenRig::Box box;
    auto playing = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)));
    auto staggered = std::make_shared<Timeline>();
    EXPECT_THROW(staggered->stagger({playing, playing}, 0.1F), std::logic_error);
    EXPECT_EQ(staggered->size(), 0U);
    staggered.reset();

    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    playing->cancel();
    EXPECT_FALSE(playing->isActive());
}

// A tween that outlives the timeline that held it belongs to no timeline anymore, and a cancelled timeline lets go of the timelines inside it.
TEST(TimelineTest, TweensOutliveTheirTimeline) {
    TweenRig rig;
    TweenRig::Box box;
    auto orphan = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false);
    auto first = std::make_shared<Timeline>();
    first->append(orphan);
    first.reset();
    auto adopting = std::make_shared<Timeline>();
    adopting->append(orphan);
    EXPECT_EQ(adopting->size(), 1U);

    auto outer = std::make_shared<Timeline>();
    auto inner = std::make_shared<Timeline>();
    outer->append(inner);
    outer->cancel();
    outer.reset();
    inner->append(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(2.0)), false));
    EXPECT_EQ(inner->size(), 1U);
}

// A tween that repeats forever gives its timeline no end, so the timeline plays on, seeks by seconds and reports no progress.
TEST(TimelineTest, PlaysOnWithATweenThatRepeatsForever) {
    TweenRig rig;
    TweenRig::Box box;
    int calls = 0;
    auto pulse = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false);
    pulse->setRepeatCount(-1);
    auto timeline = std::make_shared<Timeline>();
    timeline->append(pulse).joinCall([&] { ++calls; });
    rig.tweens.add(timeline);
    rig.step(0.25);
    EXPECT_DOUBLE_EQ(box.x, 2.5);
    rig.step(1.25);
    EXPECT_DOUBLE_EQ(box.x, 5.0);
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(timeline->isCompleted());
    EXPECT_FLOAT_EQ(timeline->getProgress(), 0.0F);

    timeline->seek(3.75F);
    EXPECT_DOUBLE_EQ(box.x, 7.5);
    timeline->setProgress(0.5F);
    EXPECT_DOUBLE_EQ(box.x, 0.0);
}

// The end of a timeline moves before the playhead once its longest item leaves, by a cancel or with its target, and the timeline then completes in the next frame.
TEST(TimelineTest, CompletesOnceItsLongestItemLeaves) {
    TweenRig rig;
    for (const bool losesTarget : {false, true}) {
        TweenRig::Box box;
        auto target = std::make_unique<TweenRig::Box>();
        int completions = 0;
        auto longest = rig.tweenX(*target, 5.0F, TweenProperty::to(Variant::fromNumber(1.0)), false);
        auto timeline = std::make_shared<Timeline>();
        timeline->append(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)), false)).join(longest);
        timeline->getCallbacks().complete = [&] { ++completions; };
        rig.tweens.add(timeline);
        rig.step(3.0);
        if (losesTarget) {
            target.reset();
        } else {
            longest->cancel();
        }

        rig.step(0.1);
        rig.step(0.1);
        EXPECT_EQ(completions, 1);
        EXPECT_EQ(rig.tweens.size(), 0U);
    }
}

// The length of a timeline is where its last item ends now, whatever its items gained since they joined.
TEST(TimelineTest, GrowsWithTheItemsInsideIt) {
    TweenRig rig;
    TweenRig::Box box;
    auto inner = std::make_shared<Timeline>();
    auto outer = std::make_shared<Timeline>();
    outer->append(inner);
    outer->setAutoRemove(false);
    inner->append(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    EXPECT_FLOAT_EQ(outer->getDuration(), 1.0F);

    // It grows while it plays, and slower items take longer.
    rig.tweens.add(outer);
    rig.step(0.5);
    auto slow = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(20.0)), false);
    inner->append(slow);
    slow->setTimeScale(0.5F);
    EXPECT_FLOAT_EQ(outer->getDuration(), 3.0F);
    rig.step(1.5);
    EXPECT_DOUBLE_EQ(box.x, 15.0);
    rig.step(1.0);
    EXPECT_DOUBLE_EQ(box.x, 20.0);
    EXPECT_TRUE(outer->isCompleted());

    // A timeline that completed stays completed until it plays again, which then reaches the new end.
    inner->append(rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(30.0)), false));
    rig.step(1.0);
    EXPECT_TRUE(outer->isCompleted());
    EXPECT_DOUBLE_EQ(box.x, 20.0);
    inner->play();
    outer->play();
    rig.step(1.0);
    EXPECT_DOUBLE_EQ(box.x, 30.0);
}

// A restart or a seek that finds the playhead at the start leaves the calls at time zero for the play that follows.
TEST(TimelineTest, PlaysTheCallsAtTimeZeroAfterARestartAtTheStart) {
    TweenRig rig;
    int calls = 0;
    auto timeline = std::make_shared<Timeline>();
    timeline->appendCall([&] { ++calls; }).appendInterval(1.0F);
    rig.tweens.add(timeline);
    timeline->restart();
    rig.step(0.1);
    EXPECT_EQ(calls, 1);

    timeline->seek(0.0F);
    timeline->seek(0.0F);
    rig.step(0.1);
    EXPECT_EQ(calls, 2);
    rig.step(0.1);
    EXPECT_EQ(calls, 2);
}

// An item that the timeline refuses opens no step, so the next one joins the step before it.
TEST(TimelineTest, ARefusedItemOpensNoStep) {
    TweenRig rig;
    std::vector<int> steps;
    auto timeline = std::make_shared<Timeline>();
    timeline->getCallbacks().step = [&](int step) { steps.push_back(step); };
    timeline->appendInterval(0.5F);
    EXPECT_THROW(timeline->append(timeline), std::logic_error);
    EXPECT_THROW(timeline->appendCall({}), std::invalid_argument);
    timeline->join(std::make_shared<PropertyTween>(1.0F));
    EXPECT_FLOAT_EQ(timeline->getDuration(), 1.0F);
    rig.tweens.add(timeline);
    rig.step(2.0);
    EXPECT_EQ(steps, std::vector<int>{0});
}

TEST(TimelineTest, JoinsIntoTheFirstStepAndPlaysCallsAtOnce) {
    TweenRig rig;
    TweenRig::Box first;
    TweenRig::Box second;

    // Joining into an empty timeline starts its first step, and the update callback receives the progress through the loop.
    auto parallel = std::make_shared<Timeline>();
    parallel->join(rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    parallel->join(rig.tweenX(second, 0.5F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    float parallelProgress = 0.0F;
    parallel->getCallbacks().update = [&parallelProgress](float value) { parallelProgress = value; };
    EXPECT_FLOAT_EQ(parallel->getDuration(), 1.0F);
    rig.tweens.add(parallel);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(first.x, 5.0);
    EXPECT_DOUBLE_EQ(second.x, 10.0);
    EXPECT_FLOAT_EQ(parallelProgress, 0.5F);

    // A timeline of calls alone takes no time, so it runs every call and step and completes at once.
    std::vector<std::string> log;
    float callsProgress = 0.0F;
    auto calls = std::make_shared<Timeline>();
    calls->joinCall([&log] { log.emplace_back("first"); });
    calls->joinCall([&log] { log.emplace_back("joined"); });
    calls->appendCall([&log] { log.emplace_back("next"); });
    calls->getCallbacks().step = [&log](int step) { log.push_back("step " + std::to_string(step)); };
    calls->getCallbacks().update = [&callsProgress](float value) { callsProgress = value; };
    EXPECT_FLOAT_EQ(calls->getDuration(), 0.0F);
    rig.tweens.add(calls);
    rig.step(0.1);
    EXPECT_EQ(log, (std::vector<std::string>{"first", "joined", "next", "step 0", "step 1"}));
    EXPECT_FLOAT_EQ(callsProgress, 1.0F);
    EXPECT_TRUE(calls->isCompleted());
    EXPECT_FALSE(calls->isActive());
}

TEST(TimelineTest, CallsMayChangeTheTimelineWhileItPlays) {
    TweenRig rig;
    TweenRig::Box first;
    TweenRig::Box second;
    std::vector<std::string> log;
    float duringCall = 0.0F;
    auto timeline = std::make_shared<Timeline>();
    auto later = rig.tweenX(second, 3.0F, TweenProperty::to(Variant::fromNumber(30.0)), false);
    timeline->append(rig.tweenX(first, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));

    // A call cancels a tween that comes after it in the same render and inserts another call, and the timeline counts only what it still holds.
    // clang-format off
    timeline->insertCall(0.5F, [&] {
        later->cancel();
        timeline->insertCall(0.75F, [&log] { log.emplace_back("inserted"); });
        duringCall = timeline->getDuration();
    });
    // clang-format on

    timeline->insert(0.5F, later);
    EXPECT_FLOAT_EQ(timeline->getDuration(), 3.5F);
    rig.tweens.add(timeline);

    rig.step(0.6);
    EXPECT_FLOAT_EQ(duringCall, 1.0F);
    EXPECT_FALSE(later->isActive());
    EXPECT_DOUBLE_EQ(second.x, 0.0);
    EXPECT_EQ(timeline->size(), 3U);
    rig.step(0.2);
    EXPECT_EQ(log, std::vector<std::string>{"inserted"});
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(first.x, 10.0);
    EXPECT_FALSE(timeline->isActive());
}

TEST(TimelineTest, TweensInsideGiveUpTheFieldsThatANewerTweenOverwrites) {
    TweenRig rig;
    TweenRig::Box box;
    TweenRig::Box other;
    auto timeline = std::make_shared<Timeline>();
    auto inside = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false);
    timeline->append(inside).join(rig.tweenX(other, 1.0F, TweenProperty::to(Variant::fromNumber(10.0)), false));
    rig.tweens.add(timeline);
    rig.step(0.5);

    auto newer = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(-10.0)), false);
    rig.tweens.overwrite(*newer);
    rig.tweens.add(newer);
    EXPECT_FALSE(inside->isActive());
    EXPECT_TRUE(timeline->isActive());
    EXPECT_EQ(timeline->size(), 1U);

    // A tween that overwrites again from the manager keeps its own fields.
    rig.tweens.overwrite(*newer);
    EXPECT_TRUE(newer->isActive());
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(box.x, -2.5);
    EXPECT_DOUBLE_EQ(other.x, 10.0);
}

TEST(TweenManagerTest, OwnerScopesCancelTweens) {
    TweenRig rig;
    TweenRig::Box box;
    auto tween = rig.tweenX(box, 1.0F, TweenProperty::to(Variant::fromNumber(1.0)));
    {
        ConnectionScope scope;
        scope.add(tween->getConnection());
    }

    EXPECT_FALSE(tween->isActive());
}

// Tweens animate the properties that a registered type marks with `animate`, by their names, as editors and data files name them.
class PropertyTrackTest : public ::testing::Test {
  protected:
    class Lamp final {
      public:
        static void describe(TypeBuilder<Lamp>& type) {
            type.name("TestLamp").validity<&Lamp::isLit>();
            type.property<&Lamp::getBrightness, &Lamp::setBrightness>("brightness", {.flags = {.animate = true}});
            type.field<&Lamp::label>("label");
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

        std::string label;
        double brightness = 0.0;
        bool lit = true;
        LifetimeSource lifetime;
    };

    void SetUp() override {
        types.add<Lamp>();
    }

    [[nodiscard]] std::unique_ptr<PropertyTrack> track(Lamp& lamp, std::string_view name, TweenProperty property) {
        return PropertyTrack::forProperty(types.get<Lamp>(), &lamp, name, lamp.lifetime.getLifetime(), std::move(property));
    }

    TypeRegistry types;
    TweenRig rig;
};

TEST_F(PropertyTrackTest, AnimatesARegisteredPropertyByItsName) {
    Lamp lamp;
    auto tween = std::make_shared<PropertyTween>(1.0F);
    tween->addTrack(track(lamp, "brightness", TweenProperty::to(Variant::fromNumber(8.0))));
    rig.tweens.add(tween);

    rig.step(0.5);
    EXPECT_DOUBLE_EQ(lamp.brightness, 4.0);
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(lamp.brightness, 8.0);
}

TEST_F(PropertyTrackTest, RefusesPropertiesThatTheTypeDoesNotAnimate) {
    Lamp lamp;
    try {
        static_cast<void>(track(lamp, "label", TweenProperty::to(Variant::fromString("On"))));
        FAIL() << "A property without the mark \"animate\" was animated.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The type \"TestLamp\" has no property \"label\" that tweens animate. Mark a property with \"animate\" when its type registers.");
    }

    EXPECT_THROW(static_cast<void>(track(lamp, "missing", TweenProperty::to(Variant::fromNumber(1.0)))), std::invalid_argument);
}

// A tween never writes into an object whose lifetime ended or that its type no longer finds usable.
TEST_F(PropertyTrackTest, StopsOnceTheObjectIsGone) {
    Lamp ended;
    auto first = std::make_shared<PropertyTween>(1.0F);
    first->addTrack(track(ended, "brightness", TweenProperty::to(Variant::fromNumber(8.0))));
    rig.tweens.add(first);
    rig.step(0.25);
    ended.lifetime.end();
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(ended.brightness, 2.0);
    EXPECT_FALSE(first->isActive());

    Lamp unlit;
    auto second = std::make_shared<PropertyTween>(1.0F);
    second->addTrack(track(unlit, "brightness", TweenProperty::to(Variant::fromNumber(8.0))));
    rig.tweens.add(second);
    rig.step(0.25);
    unlit.lit = false;
    rig.step(0.5);
    EXPECT_DOUBLE_EQ(unlit.brightness, 2.0);

    // The write that found the object unusable ends the tween in its next step.
    rig.step(0.1);
    EXPECT_FALSE(second->isActive());
}

} // namespace haylen::core
