#include <gtest/gtest.h>

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/RecognizerProvider.hpp"
#include "haylen/input/Recognizers.hpp"
#include "haylen/input/RecognizersClient.hpp"
#include "haylen/input/TouchPhase.hpp"
#include "haylen/platform/Event.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The recognizers of gestures that plugins add through `haylen.input.Recognizers`, whose gestures join the gestures of the engine in the frame that recognizes them.
class RecognizersTest : public ::testing::Test {
  protected:
    // A recognizer of strokes, a finger that lifts to the right of where it touched, which records the phases of the fingers it reads.
    class Stroke final : public RecognizerProvider {
      public:
        void update(const RecognizerClient::Frame& frame) override {
            for (const HaylenInputRecognizerFinger& form : frame.fingers) {
                const RecognizerClient::Finger finger = RecognizerClient::Finger::fromC(form);
                phases.emplace_back(core::EnumNames<TouchPhase>::name(finger.phase));
                const math::Vec2 travel = finger.position - finger.start;
                if (finger.phase == TouchPhase::Ended && travel.x > 0.0F) {
                    service.emit(handle, {.type = "stroke", .position = finger.position, .delta = travel, .scale = 1.0F, .rotation = 0.0F});
                }
            }
        }
        void cancel() override {
            ++cancels;
        }

        RecognizersClient service;
        HaylenHandle handle = 0;
        std::vector<std::string> phases;
        int cancels = 0;
    };

    void SetUp() override {
        engine = &fixture.engine();
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
        stroke.service = RecognizersClient(engine->findObject(core::Names::intern(RecognizersClient::kName)));
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    [[nodiscard]] HaylenHandle add(std::string_view type) {
        const std::array<HaylenString, 1> types{core::ContractValues::toC(type)};
        return stroke.service.add(stroke.getClient(), types, owner);
    }

    void touch(platform::Event::Type type, math::Vec2 position) {
        platform::Event event{.type = type};
        event.touches[0] = {.id = 1, .position = position, .changed = true};
        event.touchCount = 1;
        engine->handleEvent(event);
        fixture.frames(1);
    }

    [[nodiscard]] std::vector<std::string> types() const {
        std::vector<std::string> names;
        for (const Gesture& gesture : engine->getService<Input>().getRecognizers().getGestures()) {
            names.emplace_back(gesture.type);
        }

        return names;
    }

    Stroke stroke;
    test::EngineFixture fixture;
    core::Engine* engine = nullptr;
    core::LifetimesClient lifetimes;
    HaylenOwner owner{};
};

// A recognizer reads the fingers of every frame, its gesture reaches the app in the frame that recognized it after the gestures of the engine, and it drops what it tracks when the window loses the focus.
TEST_F(RecognizersTest, AddsTheGesturesOfAPluginToTheGesturesOfTheFrame) {
    stroke.handle = add("stroke");
    touch(platform::Event::Type::TouchBegan, {100.0F, 100.0F});
    touch(platform::Event::Type::TouchMoved, {400.0F, 100.0F});
    EXPECT_TRUE(types().empty());

    touch(platform::Event::Type::TouchEnded, {400.0F, 100.0F});
    const std::span<const Gesture> recognized = engine->getService<Input>().getRecognizers().getGestures();
    ASSERT_FALSE(recognized.empty());
    EXPECT_EQ(recognized.back().type, "stroke");
    EXPECT_GT(recognized.back().delta.x, 0.0F);
    EXPECT_EQ(stroke.phases, (std::vector<std::string>{"began", "moved", "ended"}));

    fixture.frames(1);
    EXPECT_TRUE(types().empty());

    // The loss of the focus also makes the app inactive, and the recognizers hear one cancel for both, then one more after they ran again.
    engine->handleEvent({.type = platform::Event::Type::FocusLost});
    EXPECT_EQ(stroke.cancels, 1);
    engine->handleEvent({.type = platform::Event::Type::FocusGained});
    fixture.frames(1);
    engine->handleEvent({.type = platform::Event::Type::FocusLost});
    EXPECT_EQ(stroke.cancels, 2);
}

// Each type of gesture belongs to one recognizer, a recognizer emits only its own types, and a recognizer that left emits nothing.
// The lists of the gestures have their room before the first gesture comes, whichever frame it comes in, so no first tap allocates in the frame that recognizes it.
TEST_F(RecognizersTest, TakesTheFirstGesturesWithoutAllocating) {
    const core::LifetimeSource keeper;
    Recognizers list;
    const std::array<std::string_view, 1> types{"loop"};
    list.add({.update = [](const Input&) {}, .cancel = nullptr}, types, keeper.getLifetime());
    const Input& input = engine->getService<Input>();
    list.update(input);

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 2; ++frame) {
        list.emit({.type = "loop", .position = {}});
        list.emit({.type = "loop", .position = {}});
        list.update(input);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(list.getGestures().size(), 2U);
}

TEST_F(RecognizersTest, KeepsEachTypeOfGestureToItsRecognizer) {
    try {
        static_cast<void>(add("tap"));
        ADD_FAILURE() << "A recognizer took the taps of the engine.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_NE(std::string(error.what()).find("The gesture type \"tap\" belongs to another recognizer already."), std::string::npos);
    }

    stroke.handle = add("stroke");
    try {
        stroke.service.emit(stroke.handle, {.type = "circle", .position = {}, .delta = {}, .scale = 1.0F, .rotation = 0.0F});
        ADD_FAILURE() << "A recognizer emitted a type that it does not name.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }

    stroke.service.remove(stroke.handle);
    try {
        stroke.service.emit(stroke.handle, {.type = "stroke", .position = {}, .delta = {}, .scale = 1.0F, .rotation = 0.0F});
        ADD_FAILURE() << "A recognizer that left emitted a gesture.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }
}

} // namespace haylen::input
