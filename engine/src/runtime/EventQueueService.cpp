#include "runtime/EventQueueService.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform {

void EventQueueService::post(const EventQueueClient::Event& event) {
    Player::postEvent(fromContract(event));
}

void EventQueueService::handle(const EventQueueClient::Event& event) {
    Player::handleEvent(fromContract(event));
}

Event EventQueueService::fromContract(const EventQueueClient::Event& value) {
    static_assert(core::EnumNames<EventQueueClient::Type>::kNames.size() == core::EnumNames<Event::Type>::kNames.size());
    static_assert(static_cast<int>(EventQueueClient::Type::Rotary) == static_cast<int>(Event::Type::Rotary));
    static_assert(static_cast<int>(EventQueueClient::MouseButton::Middle) == static_cast<int>(input::MouseButton::Middle));
    static_assert(static_cast<int>(DisplaysClient::ScrollPhase::Momentum) == static_cast<int>(Event::ScrollPhase::Momentum));
    static_assert(static_cast<int>(EventQueueClient::TextAction::ExtendPageDown) == static_cast<int>(TextInput::Action::ExtendPageDown));
    static_assert(static_cast<int>(TextInputClient::EditCommand::SelectAll) == static_cast<int>(TextInput::EditCommand::SelectAll));
    static_assert(static_cast<int>(SystemStateClient::MemoryLevel::Critical) == static_cast<int>(Event::MemoryLevel::Critical));
    requireKnown(value.type, "type");
    requireKnown(value.mouseButton, "mouseButton");
    requireKnown(value.scrollPhase, "scrollPhase");
    requireKnown(value.textAction, "textAction");
    requireKnown(value.textCommand, "textCommand");
    requireKnown(value.memoryLevel, "memoryLevel");

    if (value.touches.size() > Event::kMaxTouchPoints) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The event carries {} fingers, and an event carries at most {}.", value.touches.size(), Event::kMaxTouchPoints));
    }

    Event event{
        .type = static_cast<Event::Type>(value.type),
        .repeat = value.repeat,
        .typedOnScreen = value.typedOnScreen,
        .fromBackButton = value.fromBackButton,
        .modifiers = {.shift = value.shift, .control = value.control, .alt = value.alt, .super = value.super},
        .character = static_cast<char32_t>(value.character),
        .mouseButton = static_cast<input::MouseButton>(value.mouseButton),
        .fromTouch = value.fromTouch,
        .fromPen = value.fromPen,
        .pen = {.pressure = value.pen.pressure, .tilt = value.pen.tilt, .rotation = value.pen.rotation},
        .position = value.position,
        .delta = value.delta,
        .rawDelta = value.rawDelta,
        .scroll = value.scroll,
        .preciseScroll = value.preciseScroll,
        .scrollPhase = static_cast<Event::ScrollPhase>(value.scrollPhase),
        .rotation = value.rotation,
        .touchCount = value.touches.size(),
        .textEdit = {.field = value.field, .revision = value.revision, .text = std::string(value.text), .selectionStart = value.selectionStart, .selectionEnd = value.selectionEnd, .compositionStart = value.compositionStart, .compositionEnd = value.compositionEnd},
        .textAction = static_cast<TextInput::Action>(value.textAction),
        .textCommand = static_cast<TextInput::EditCommand>(value.textCommand),
        .keyboardFrame = value.keyboardFrame,
        .online = value.online,
        .memoryLevel = static_cast<Event::MemoryLevel>(value.memoryLevel),
        .output = value.output,
        .display = std::string(value.display),
    };

    for (std::size_t index = 0; index < value.touches.size(); ++index) {
        const HaylenPlatformEventQueueTouchPoint& touch = value.touches[index];
        const Pen pen{.pressure = touch.pen.pressure, .tilt = core::ContractValues::fromC(touch.pen.tilt), .rotation = touch.pen.rotation};
        event.touches[index] = {.id = touch.id, .position = core::ContractValues::fromC(touch.position), .changed = touch.changed, .fromPen = touch.fromPen, .pen = pen};
    }

    if (!value.key.empty()) {
        const std::optional<input::Key> key = core::EnumNames<input::Key>::fromName(value.key);
        if (!key) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The event names the key \"{}\", which Haylen does not know. Name the key as scripts name keys, such as \"space\" or \"left\", or leave the key empty for a key that Haylen does not know.", value.key));
        }

        event.key = *key;
    }

    return event;
}

template <typename T> void EventQueueService::requireKnown(T value, std::string_view field) {
    if (static_cast<std::size_t>(value) >= core::EnumNames<T>::kNames.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The field \"{}\" of the event holds {}, which is none of its values. Pass one of the values that the contract describes for it.", field, static_cast<std::size_t>(value)));
    }
}

} // namespace haylen::platform
