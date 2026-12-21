#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "platform/EventQueueService.hpp"

namespace haylen::platform {

class EventQueueServiceTest : public ::testing::Test {
  protected:
    // A finger of the contract, as a runtime of a port writes it.
    [[nodiscard]] static HaylenPlatformEventQueueTouchPoint finger(std::uint64_t id, math::Vec2 position) {
        return EventQueueClient::TouchPoint::toC({.id = id, .position = position, .changed = true});
    }

    // Tells the result that the queue refuses an event with, or success when it takes it.
    [[nodiscard]] static HaylenResult refusal(const EventQueueClient::Event& event) {
        try {
            static_cast<void>(EventQueueService::fromContract(event));
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }
};

// Every field of an event of the contract reaches the event of the engine, so a port tells the player all that a runtime of the engine tells it.
TEST_F(EventQueueServiceTest, CarriesEveryFieldOfAnEventThroughTheContract) {
    const Event key = EventQueueService::fromContract({.type = EventQueueClient::Type::KeyDown, .key = "space", .repeat = true, .fromBackButton = true, .shift = true, .super = true});
    EXPECT_EQ(key.type, Event::Type::KeyDown);
    EXPECT_EQ(key.key, input::Key::Space);
    EXPECT_TRUE(key.repeat);
    EXPECT_TRUE(key.fromBackButton);
    EXPECT_TRUE(key.modifiers.shift && key.modifiers.super && !key.modifiers.control && !key.modifiers.alt);

    const std::array<HaylenPlatformEventQueueTouchPoint, 2> fingers{finger(3, {10.0F, 20.0F}), finger(4, {30.0F, 40.0F})};
    const Event touch = EventQueueService::fromContract({.type = EventQueueClient::Type::TouchMoved, .touches = fingers, .output = 2, .display = "maps.car"});
    ASSERT_EQ(touch.touchCount, 2U);
    EXPECT_EQ(touch.touches[1].id, 4U);
    EXPECT_EQ(touch.touches[1].position, (math::Vec2{30.0F, 40.0F}));
    EXPECT_TRUE(touch.touches[0].changed);
    EXPECT_EQ(touch.output, 2U);
    EXPECT_EQ(touch.display, "maps.car");

    const std::array<HaylenPlatformEventQueueTouchPoint, 1> tips{EventQueueClient::TouchPoint::toC({.id = 5, .changed = true, .fromPen = true, .pen = {.pressure = 0.5F, .tilt = {0.25F, -0.5F}, .rotation = 1.0F}})};
    const Event stroke = EventQueueService::fromContract({.type = EventQueueClient::Type::TouchBegan, .touches = tips});
    ASSERT_EQ(stroke.touchCount, 1U);
    EXPECT_TRUE(stroke.touches[0].fromPen);
    EXPECT_EQ(stroke.touches[0].pen.pressure, 0.5F);
    EXPECT_EQ(stroke.touches[0].pen.tilt, (math::Vec2{0.25F, -0.5F}));
    EXPECT_EQ(stroke.touches[0].pen.rotation, 1.0F);
    EXPECT_FALSE(touch.touches[0].fromPen);

    const Event hover = EventQueueService::fromContract({.type = EventQueueClient::Type::MouseMove, .fromPen = true, .pen = {.tilt = {0.5F, 0.0F}, .rotation = -1.0F}});
    EXPECT_TRUE(hover.fromPen);
    EXPECT_EQ(hover.pen.tilt, (math::Vec2{0.5F, 0.0F}));
    EXPECT_EQ(hover.pen.rotation, -1.0F);

    const Event edit = EventQueueService::fromContract({.type = EventQueueClient::Type::TextEdited, .field = 9, .revision = 5, .text = "Ilha", .selectionStart = 4, .selectionEnd = 4, .compositionStart = 2, .compositionEnd = 4});
    EXPECT_EQ(edit.textEdit.field, 9U);
    EXPECT_EQ(edit.textEdit.revision, 5U);
    EXPECT_EQ(edit.textEdit.text, "Ilha");
    EXPECT_TRUE(edit.textEdit.isComposing());

    const Event filled = EventQueueService::fromContract({.type = EventQueueClient::Type::TextAutofilled, .field = 12, .text = "ana@example.com"});
    EXPECT_EQ(filled.type, Event::Type::TextAutofilled);
    EXPECT_EQ(filled.textEdit.field, 12U);
    EXPECT_EQ(filled.textEdit.text, "ana@example.com");

    const Event command = EventQueueService::fromContract({.type = EventQueueClient::Type::TextCommand, .field = 9, .textCommand = TextInputClient::EditCommand::Paste});
    EXPECT_EQ(command.textCommand, TextInput::EditCommand::Paste);

    const Event scroll = EventQueueService::fromContract({.type = EventQueueClient::Type::MouseScroll, .mouseButton = EventQueueClient::MouseButton::Middle, .scroll = {0.0F, -3.0F}, .preciseScroll = true, .scrollPhase = DisplaysClient::ScrollPhase::Momentum});
    EXPECT_EQ(scroll.mouseButton, input::MouseButton::Middle);
    EXPECT_EQ(scroll.scroll, (math::Vec2{0.0F, -3.0F}));
    EXPECT_EQ(scroll.scrollPhase, Event::ScrollPhase::Momentum);

    const Event system = EventQueueService::fromContract({.type = EventQueueClient::Type::LowMemory, .textAction = EventQueueClient::TextAction::Dismissed, .keyboardFrame = {0.0F, 300.0F, 400.0F, 200.0F}, .online = true, .memoryLevel = SystemStateClient::MemoryLevel::Critical});
    EXPECT_EQ(system.memoryLevel, Event::MemoryLevel::Critical);
    EXPECT_EQ(system.textAction, TextInput::Action::Dismissed);
    EXPECT_EQ(system.keyboardFrame, (math::Rect2D{0.0F, 300.0F, 400.0F, 200.0F}));
    EXPECT_TRUE(system.online);
}

// A key without a name is one that the platform reports and the engine does not know, while a name that Haylen does not know, a value of no enum and more fingers than an event carries are mistakes of the runtime, which the queue refuses instead of handing the app an event that never happened.
TEST_F(EventQueueServiceTest, RefusesAnEventThatHoldsNoValueOfItsFields) {
    EXPECT_EQ(EventQueueService::fromContract({.type = EventQueueClient::Type::KeyUp}).key, input::Key::Unknown);
    EXPECT_EQ(refusal({.type = EventQueueClient::Type::KeyDown, .key = "hyperspace"}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusal({.type = static_cast<EventQueueClient::Type>(core::EnumNames<Event::Type>::kNames.size())}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusal({.type = EventQueueClient::Type::MouseDown, .mouseButton = static_cast<EventQueueClient::MouseButton>(3)}), HAYLEN_RESULT_INVALID);

    std::array<HaylenPlatformEventQueueTouchPoint, Event::kMaxTouchPoints + 1> fingers{};
    for (std::uint64_t index = 0; index < fingers.size(); ++index) {
        fingers[index] = finger(index, {});
    }

    EXPECT_EQ(refusal({.type = EventQueueClient::Type::TouchBegan, .touches = fingers}), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::platform
