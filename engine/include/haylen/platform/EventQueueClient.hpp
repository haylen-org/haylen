// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9d33eb8c4224a8b2d15b0ed92eb94b15586dd1cd0440ee523f56336fa5701286`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/DisplaysClient.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/TextInputClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.EventQueue`, which calls the table of its provider. The events of the window and of the player that the runtime of every platform hands the engine: keys, text, the mouse, touches, the edits of native text fields and what happens to the window and the app. Positions are in the pixels of the framebuffer. The engine provides it, and the runtime of every platform posts the events it receives from any thread.
class EventQueueClient final {
  public:
    // What happened.
    enum class Type : std::uint32_t {
        KeyDown,
        KeyUp,
        Character,
        MouseDown,
        MouseUp,
        MouseMove,
        MouseScroll,
        MouseEnter,
        MouseLeave,
        TouchBegan,
        TouchMoved,
        TouchEnded,
        TouchCancelled,
        Resized,
        Suspended,
        Resumed,
        FocusGained,
        FocusLost,
        QuitRequested,
        LowMemory,
        TextEdited,
        TextAction,
        KeyboardChanged,
        NetworkChanged,
        InterruptionBegan,
        InterruptionEnded,
        WindowMoved,
        DisplaysChanged,
        OutputChanged,
        AudioServicesReset,
        WindowAttached,
        WindowDetached,
        TextCommand,
        TextAutofilled,
        Rotary,
    };

    // A button of the mouse.
    enum class MouseButton : std::uint32_t {
        Left,
        Right,
        Middle,
        Back,
        Forward,
    };

    // What the person asked for with a key of a native text field or by closing its keyboard.
    enum class TextAction : std::uint32_t {
        Submit,
        Next,
        Cancel,
        Dismissed,
        PreviousChoice,
        NextChoice,
        Choose,
        MoveRowUp,
        MoveRowDown,
        MoveRowLeft,
        MoveRowRight,
        MoveRowStart,
        MoveRowEnd,
        MovePageUp,
        MovePageDown,
        ExtendRowUp,
        ExtendRowDown,
        ExtendRowLeft,
        ExtendRowRight,
        ExtendRowStart,
        ExtendRowEnd,
        ExtendPageUp,
        ExtendPageDown,
        Previous,
        Undo,
        Redo,
    };

    // What a pen reports besides its place, which a platform or a pen that does not report a value leaves at rest.
    struct Pen {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EVENT_QUEUE_PEN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EventQueue.Pen";

        float pressure{};
        haylen::math::Vec2 tilt{};
        float rotation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEventQueuePen toC(const Pen& value) noexcept {
            HaylenPlatformEventQueuePen result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.pressure = value.pressure;
            result.tilt = haylen::core::ContractValues::toC(value.tilt);
            result.rotation = value.rotation;
            return result;
        }
        [[nodiscard]] static Pen fromC(const HaylenPlatformEventQueuePen& value) noexcept {
            Pen result;
            result.pressure = value.pressure;
            result.tilt = haylen::core::ContractValues::fromC(value.tilt);
            result.rotation = value.rotation;
            result.next = value.header.next;
            return result;
        }
    };

    // A finger on the screen, or a pen that touches it.
    struct TouchPoint {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EVENT_QUEUE_TOUCH_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EventQueue.TouchPoint";

        std::uint64_t id{};
        haylen::math::Vec2 position{};
        bool changed{};
        bool fromPen{};
        EventQueueClient::Pen pen{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEventQueueTouchPoint toC(const TouchPoint& value) noexcept {
            HaylenPlatformEventQueueTouchPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.changed = value.changed;
            result.fromPen = value.fromPen;
            result.pen = EventQueueClient::Pen::toC(value.pen);
            return result;
        }
        [[nodiscard]] static TouchPoint fromC(const HaylenPlatformEventQueueTouchPoint& value) noexcept {
            TouchPoint result;
            result.id = value.id;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.changed = value.changed;
            result.fromPen = value.fromPen;
            result.pen = EventQueueClient::Pen::fromC(value.pen);
            result.next = value.header.next;
            return result;
        }
    };

    // An event, whose fields beyond `type` carry what its type tells.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EVENT_QUEUE_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EventQueue.Event";

        EventQueueClient::Type type{};
        std::string_view key{};
        bool repeat{};
        bool typedOnScreen{};
        bool fromBackButton{};
        bool shift{};
        bool control{};
        bool alt{};
        bool super{};
        std::uint32_t character{};
        EventQueueClient::MouseButton mouseButton{};
        bool fromTouch{};
        bool fromPen{};
        EventQueueClient::Pen pen{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 delta{};
        haylen::math::Vec2 rawDelta{};
        haylen::math::Vec2 scroll{};
        bool preciseScroll{};
        DisplaysClient::ScrollPhase scrollPhase{};
        float rotation{};
        std::span<const HaylenPlatformEventQueueTouchPoint> touches{};
        std::uint64_t field{};
        std::uint64_t revision{};
        std::string_view text{};
        std::int32_t selectionStart{};
        std::int32_t selectionEnd{};
        bool composing{};
        std::int32_t compositionStart{};
        std::int32_t compositionEnd{};
        EventQueueClient::TextAction textAction{};
        TextInputClient::EditCommand textCommand{};
        haylen::math::Rect2D keyboardFrame{};
        bool online{};
        SystemStateClient::MemoryLevel memoryLevel{};
        std::uint32_t output{};
        std::string_view display{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEventQueueEvent toC(const Event& value) noexcept {
            HaylenPlatformEventQueueEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.key = haylen::core::ContractValues::toC(value.key);
            result.repeat = value.repeat;
            result.typedOnScreen = value.typedOnScreen;
            result.fromBackButton = value.fromBackButton;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.character = value.character;
            result.mouseButton = static_cast<std::uint32_t>(value.mouseButton);
            result.fromTouch = value.fromTouch;
            result.fromPen = value.fromPen;
            result.pen = EventQueueClient::Pen::toC(value.pen);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.delta = haylen::core::ContractValues::toC(value.delta);
            result.rawDelta = haylen::core::ContractValues::toC(value.rawDelta);
            result.scroll = haylen::core::ContractValues::toC(value.scroll);
            result.preciseScroll = value.preciseScroll;
            result.scrollPhase = static_cast<std::uint32_t>(value.scrollPhase);
            result.rotation = value.rotation;
            result.touches = value.touches.data();
            result.touchesCount = value.touches.size();
            result.field = value.field;
            result.revision = value.revision;
            result.text = haylen::core::ContractValues::toC(value.text);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.composing = value.composing;
            result.compositionStart = value.compositionStart;
            result.compositionEnd = value.compositionEnd;
            result.textAction = static_cast<std::uint32_t>(value.textAction);
            result.textCommand = static_cast<std::uint32_t>(value.textCommand);
            result.keyboardFrame = haylen::core::ContractValues::toC(value.keyboardFrame);
            result.online = value.online;
            result.memoryLevel = static_cast<std::uint32_t>(value.memoryLevel);
            result.output = value.output;
            result.display = haylen::core::ContractValues::toC(value.display);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformEventQueueEvent& value) noexcept {
            Event result;
            result.type = static_cast<EventQueueClient::Type>(value.type);
            result.key = haylen::core::ContractValues::fromC(value.key);
            result.repeat = value.repeat;
            result.typedOnScreen = value.typedOnScreen;
            result.fromBackButton = value.fromBackButton;
            result.shift = value.shift;
            result.control = value.control;
            result.alt = value.alt;
            result.super = value.super;
            result.character = value.character;
            result.mouseButton = static_cast<EventQueueClient::MouseButton>(value.mouseButton);
            result.fromTouch = value.fromTouch;
            result.fromPen = value.fromPen;
            result.pen = EventQueueClient::Pen::fromC(value.pen);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.delta = haylen::core::ContractValues::fromC(value.delta);
            result.rawDelta = haylen::core::ContractValues::fromC(value.rawDelta);
            result.scroll = haylen::core::ContractValues::fromC(value.scroll);
            result.preciseScroll = value.preciseScroll;
            result.scrollPhase = static_cast<DisplaysClient::ScrollPhase>(value.scrollPhase);
            result.rotation = value.rotation;
            result.touches = value.touchesCount == 0 ? std::span<const HaylenPlatformEventQueueTouchPoint>() : std::span<const HaylenPlatformEventQueueTouchPoint>(value.touches, value.touchesCount);
            result.field = value.field;
            result.revision = value.revision;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.composing = value.composing;
            result.compositionStart = value.compositionStart;
            result.compositionEnd = value.compositionEnd;
            result.textAction = static_cast<EventQueueClient::TextAction>(value.textAction);
            result.textCommand = static_cast<TextInputClient::EditCommand>(value.textCommand);
            result.keyboardFrame = haylen::core::ContractValues::fromC(value.keyboardFrame);
            result.online = value.online;
            result.memoryLevel = static_cast<SystemStateClient::MemoryLevel>(value.memoryLevel);
            result.output = value.output;
            result.display = haylen::core::ContractValues::fromC(value.display);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.EventQueue";

    EventQueueClient() = default;
    explicit EventQueueClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformEventQueueTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void post(const EventQueueClient::Event& event) const {
        const HaylenPlatformEventQueueEvent eventValue = EventQueueClient::Event::toC(event);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->post(self, &eventValue, failure.getError());
        failure.check(code, kName, "post");
    }

    void handle(const EventQueueClient::Event& event) const {
        const HaylenPlatformEventQueueEvent eventValue = EventQueueClient::Event::toC(event);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handle(self, &eventValue, failure.getError());
        failure.check(code, kName, "handle");
    }

  private:
    const HaylenPlatformEventQueueTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::EventQueueClient::Type> : EnumTable<haylen::platform::EventQueueClient::Type> {
    static constexpr std::array<Entry, 35> kNames{{{"keyDown", Value::KeyDown}, {"keyUp", Value::KeyUp}, {"character", Value::Character}, {"mouseDown", Value::MouseDown}, {"mouseUp", Value::MouseUp}, {"mouseMove", Value::MouseMove}, {"mouseScroll", Value::MouseScroll}, {"mouseEnter", Value::MouseEnter}, {"mouseLeave", Value::MouseLeave}, {"touchBegan", Value::TouchBegan}, {"touchMoved", Value::TouchMoved}, {"touchEnded", Value::TouchEnded}, {"touchCancelled", Value::TouchCancelled}, {"resized", Value::Resized}, {"suspended", Value::Suspended}, {"resumed", Value::Resumed}, {"focusGained", Value::FocusGained}, {"focusLost", Value::FocusLost}, {"quitRequested", Value::QuitRequested}, {"lowMemory", Value::LowMemory}, {"textEdited", Value::TextEdited}, {"textAction", Value::TextAction}, {"keyboardChanged", Value::KeyboardChanged}, {"networkChanged", Value::NetworkChanged}, {"interruptionBegan", Value::InterruptionBegan}, {"interruptionEnded", Value::InterruptionEnded}, {"windowMoved", Value::WindowMoved}, {"displaysChanged", Value::DisplaysChanged}, {"outputChanged", Value::OutputChanged}, {"audioServicesReset", Value::AudioServicesReset}, {"windowAttached", Value::WindowAttached}, {"windowDetached", Value::WindowDetached}, {"textCommand", Value::TextCommand}, {"textAutofilled", Value::TextAutofilled}, {"rotary", Value::Rotary}}};
};

template <> struct EnumNames<haylen::platform::EventQueueClient::MouseButton> : EnumTable<haylen::platform::EventQueueClient::MouseButton> {
    static constexpr std::array<Entry, 5> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"middle", Value::Middle}, {"back", Value::Back}, {"forward", Value::Forward}}};
};

template <> struct EnumNames<haylen::platform::EventQueueClient::TextAction> : EnumTable<haylen::platform::EventQueueClient::TextAction> {
    static constexpr std::array<Entry, 26> kNames{{{"submit", Value::Submit}, {"next", Value::Next}, {"cancel", Value::Cancel}, {"dismissed", Value::Dismissed}, {"previousChoice", Value::PreviousChoice}, {"nextChoice", Value::NextChoice}, {"choose", Value::Choose}, {"moveRowUp", Value::MoveRowUp}, {"moveRowDown", Value::MoveRowDown}, {"moveRowLeft", Value::MoveRowLeft}, {"moveRowRight", Value::MoveRowRight}, {"moveRowStart", Value::MoveRowStart}, {"moveRowEnd", Value::MoveRowEnd}, {"movePageUp", Value::MovePageUp}, {"movePageDown", Value::MovePageDown}, {"extendRowUp", Value::ExtendRowUp}, {"extendRowDown", Value::ExtendRowDown}, {"extendRowLeft", Value::ExtendRowLeft}, {"extendRowRight", Value::ExtendRowRight}, {"extendRowStart", Value::ExtendRowStart}, {"extendRowEnd", Value::ExtendRowEnd}, {"extendPageUp", Value::ExtendPageUp}, {"extendPageDown", Value::ExtendPageDown}, {"previous", Value::Previous}, {"undo", Value::Undo}, {"redo", Value::Redo}}};
};

} // namespace haylen::core
