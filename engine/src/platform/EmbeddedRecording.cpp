#include "haylen/platform/EmbeddedRecording.hpp"

#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::platform {

bool EmbeddedRecording::keeps(const Event& event) noexcept {
    return event.isInput() || event.type == Event::Type::FocusGained || event.type == Event::Type::FocusLost;
}

void EmbeddedRecording::add(Frame frame) {
    if (frames.size() >= kMaxFrames) {
        throw std::length_error("A recording of an embedded app holds at most 2097152 frames, more than nine hours at 60 frames per second.");
    }

    frames.push_back(std::move(frame));
}

double EmbeddedRecording::getDuration() const noexcept {
    double seconds = 0.0;
    for (const Frame& frame : frames) {
        seconds += frame.seconds;
    }

    return seconds;
}

std::string EmbeddedRecording::encode() const {
    core::Json list = core::Json::array();
    for (const Frame& frame : frames) {
        core::Json item{{"seconds", frame.seconds}};
        if (frame.hostFrameRate) {
            item["hostFrameRate"] = *frame.hostFrameRate;
        }

        for (const Event& event : frame.events) {
            item["events"].push_back(writeEvent(event));
        }

        for (const Gamepad& gamepad : frame.gamepads) {
            item["gamepads"].push_back(writeGamepad(gamepad));
        }

        list.push_back(std::move(item));
    }

    const core::Json document{{"version", kVersion}, {"width", width}, {"height", height}, {"frames", std::move(list)}};
    return document.dump();
}

EmbeddedRecording EmbeddedRecording::decode(std::string_view bytes) {
    const core::Json document = core::JsonReader::parseSubject(bytes, kSubject);
    const core::JsonReader reader = core::JsonReader::fromSubject(document, std::string(kSubject));
    reader.requireObject({"version", "width", "height", "frames"});
    if (reader.at("version").readInteger() != kVersion) {
        throw std::invalid_argument("The recording of an embedded app was made by another version of Haylen. Record the run again.");
    }

    EmbeddedRecording recording(reader.at("width").readWhole<int>(), reader.at("height").readWhole<int>());
    const core::JsonReader list = reader.at("frames").requireList();
    for (std::size_t index = 0; index < list.size(); ++index) {
        const core::JsonReader item = list.item(index);
        item.requireObject({"seconds", "hostFrameRate", "events", "gamepads"});
        Frame frame;
        frame.seconds = item.at("seconds").readNumber();
        if (frame.seconds < 0.0) {
            item.at("seconds").fail("a number of seconds from 0");
        }

        if (const std::optional<core::JsonReader> rate = item.find("hostFrameRate")) {
            frame.hostFrameRate = rate->readWhole<int>();
            if (*frame.hostFrameRate < 1 || *frame.hostFrameRate > Window::kMaxFrameRate) {
                rate->fail(std::format("a whole number of frames per second from 1 to {}", Window::kMaxFrameRate));
            }
        }

        if (const std::optional<core::JsonReader> events = item.find("events")) {
            events->requireList();
            for (std::size_t place = 0; place < events->size(); ++place) {
                frame.events.push_back(readEvent(events->item(place)));
            }
        }

        if (const std::optional<core::JsonReader> gamepads = item.find("gamepads")) {
            gamepads->requireList();
            for (std::size_t place = 0; place < gamepads->size(); ++place) {
                frame.gamepads.push_back(readGamepad(gamepads->item(place)));
            }
        }

        recording.add(std::move(frame));
    }

    return recording;
}

// An event holds only what differs from an event without anything, so a recording of a drag stays small.
core::Json EmbeddedRecording::writeEvent(const Event& event) {
    core::Json object{{"type", core::EnumNames<Event::Type>::name(event.type)}};
    if (event.time != 0) {
        object["time"] = static_cast<std::int64_t>(event.time) - static_cast<std::int64_t>(kStart);
    }

    if (event.key != input::Key::Unknown) {
        object["key"] = core::EnumNames<input::Key>::name(event.key);
    }

    if (event.character != 0) {
        object["character"] = static_cast<std::uint32_t>(event.character);
    }

    if (event.type == Event::Type::MouseDown || event.type == Event::Type::MouseUp) {
        object["button"] = core::EnumNames<input::MouseButton>::name(event.mouseButton);
    }

    writeFlag(object, "repeat", event.repeat);
    writeFlag(object, "typedOnScreen", event.typedOnScreen);
    writeFlag(object, "fromBackButton", event.fromBackButton);
    writeFlag(object, "posted", event.posted);
    writeFlag(object, "shift", event.modifiers.shift);
    writeFlag(object, "control", event.modifiers.control);
    writeFlag(object, "alt", event.modifiers.alt);
    writeFlag(object, "super", event.modifiers.super);
    writeFlag(object, "fromTouch", event.fromTouch);
    writeFlag(object, "resampled", event.resampled);
    if (event.fromPen) {
        object["pen"] = writePen(event.pen);
    }

    writeVec(object, "position", event.position);
    writeVec(object, "delta", event.delta);
    writeVec(object, "rawDelta", event.rawDelta);
    writeVec(object, "scroll", event.scroll);
    writeFlag(object, "preciseScroll", event.preciseScroll);
    if (event.scrollPhase != Event::ScrollPhase::None) {
        object["scrollPhase"] = core::EnumNames<Event::ScrollPhase>::name(event.scrollPhase);
    }

    if (event.rotation != 0.0F) {
        object["rotation"] = core::JsonNumber::fromFloat(event.rotation);
    }

    if (event.touchCount > 0) {
        object["touches"] = writeTouches(event);
    }

    if (event.type == Event::Type::TextEdited || event.type == Event::Type::TextAction || event.type == Event::Type::TextCommand || event.type == Event::Type::TextAutofilled) {
        object["edit"] = writeEdit(event.textEdit);
    }

    if (event.type == Event::Type::TextAction) {
        object["action"] = core::EnumNames<TextInput::Action>::name(event.textAction);
    }

    if (event.type == Event::Type::TextCommand) {
        object["command"] = core::EnumNames<TextInput::EditCommand>::name(event.textCommand);
    }

    return object;
}

Event EmbeddedRecording::readEvent(const core::JsonReader& reader) {
    reader.requireObject({"type", "time", "key", "character", "button", "repeat", "typedOnScreen", "fromBackButton", "posted", "shift", "control", "alt", "super", "fromTouch", "resampled", "pen", "position", "delta", "rawDelta", "scroll", "preciseScroll", "scrollPhase", "rotation", "touches", "edit", "action", "command"});
    Event event{.type = reader.at("type").readName<Event::Type>()};
    if (!keeps(event)) {
        reader.at("type").fail("a type of input or a change of the focus");
    }

    if (const std::optional<core::JsonReader> time = reader.find("time")) {
        const std::int64_t start = static_cast<std::int64_t>(kStart);
        const std::int64_t value = time->readInteger();
        if (value <= -start || value > std::numeric_limits<std::int64_t>::max() / 2) {
            time->fail("a number of nanoseconds since the recording started");
        }

        event.time = static_cast<std::uint64_t>(start + value);
    }

    reader.readInto("key", event.key);
    event.character = static_cast<char32_t>(reader.readWhole<std::uint32_t>("character", 0));
    reader.readInto("button", event.mouseButton);
    reader.readInto("repeat", event.repeat);
    reader.readInto("typedOnScreen", event.typedOnScreen);
    reader.readInto("fromBackButton", event.fromBackButton);
    reader.readInto("posted", event.posted);
    reader.readInto("shift", event.modifiers.shift);
    reader.readInto("control", event.modifiers.control);
    reader.readInto("alt", event.modifiers.alt);
    reader.readInto("super", event.modifiers.super);
    reader.readInto("fromTouch", event.fromTouch);
    reader.readInto("resampled", event.resampled);
    if (const std::optional<core::JsonReader> pen = reader.find("pen")) {
        event.fromPen = true;
        event.pen = readPen(*pen);
    }

    reader.readInto("position", event.position);
    reader.readInto("delta", event.delta);
    reader.readInto("rawDelta", event.rawDelta);
    reader.readInto("scroll", event.scroll);
    reader.readInto("preciseScroll", event.preciseScroll);
    reader.readInto("scrollPhase", event.scrollPhase);
    reader.readInto("rotation", event.rotation);
    if (const std::optional<core::JsonReader> touches = reader.find("touches")) {
        readTouches(*touches, event);
    }

    if (const std::optional<core::JsonReader> edit = reader.find("edit")) {
        event.textEdit = readEdit(*edit);
    }

    reader.readInto("action", event.textAction);
    reader.readInto("command", event.textCommand);
    return event;
}

core::Json EmbeddedRecording::writeButtons(const Buttons& buttons) {
    core::Json names = core::Json::array();
    for (std::size_t index = 0; index < buttons.size(); ++index) {
        if (buttons[index]) {
            names.push_back(core::EnumNames<input::GamepadButton>::name(static_cast<input::GamepadButton>(index)));
        }
    }

    return names;
}

EmbeddedRecording::Buttons EmbeddedRecording::readButtons(const core::JsonReader& reader) {
    const core::JsonReader names = reader.requireList();
    Buttons buttons{};
    for (std::size_t index = 0; index < names.size(); ++index) {
        buttons[static_cast<std::size_t>(names.item(index).readName<input::GamepadButton>())] = true;
    }

    return buttons;
}

core::Json EmbeddedRecording::writeGamepad(const Gamepad& gamepad) {
    core::Json object{{"slot", gamepad.slot}, {"connected", gamepad.connected}};
    if (!gamepad.connected) {
        return object;
    }

    object["name"] = gamepad.name;
    object["labels"] = core::EnumNames<GamepadLabels>::name(gamepad.labels);
    object["buttons"] = writeButtons(gamepad.buttons);
    object["pressed"] = writeButtons(gamepad.pressed);
    object["axes"] = core::Json::array();
    for (const float axis : gamepad.axes) {
        object["axes"].push_back(core::JsonNumber::fromFloat(axis));
    }

    return object;
}

EmbeddedRecording::Gamepad EmbeddedRecording::readGamepad(const core::JsonReader& reader) {
    reader.requireObject({"slot", "connected", "name", "labels", "buttons", "pressed", "axes"});
    Gamepad gamepad{.slot = reader.at("slot").readWhole<std::size_t>(), .connected = reader.at("connected").readBool()};
    if (gamepad.slot >= input::Input::kMaxGamepads) {
        reader.at("slot").fail(std::format("a slot from 0 to {}", input::Input::kMaxGamepads - 1));
    }

    if (!gamepad.connected) {
        return gamepad;
    }

    gamepad.name = reader.at("name").readText();
    gamepad.labels = reader.at("labels").readName<GamepadLabels>();
    gamepad.buttons = readButtons(reader.at("buttons"));
    gamepad.pressed = readButtons(reader.at("pressed"));
    const core::JsonReader axes = reader.at("axes").requireList();
    if (axes.size() != gamepad.axes.size()) {
        axes.fail("a list of 6 numbers");
    }

    for (std::size_t index = 0; index < gamepad.axes.size(); ++index) {
        gamepad.axes[index] = axes.item(index).readFloat(-1.0F, 1.0F);
    }

    return gamepad;
}

core::Json EmbeddedRecording::writePen(const Pen& pen) {
    return {{"pressure", core::JsonNumber::fromFloat(pen.pressure)}, {"tilt", writeVec(pen.tilt)}, {"rotation", core::JsonNumber::fromFloat(pen.rotation)}};
}

Pen EmbeddedRecording::readPen(const core::JsonReader& reader) {
    reader.requireObject({"pressure", "tilt", "rotation"});
    return {.pressure = reader.at("pressure").readFloat(), .tilt = reader.at("tilt").readVec2(), .rotation = reader.at("rotation").readFloat()};
}

core::Json EmbeddedRecording::writeTouches(const Event& event) {
    core::Json list = core::Json::array();
    for (std::size_t index = 0; index < event.touchCount; ++index) {
        const TouchPoint& touch = event.touches[index];
        core::Json item{{"id", touch.id}, {"position", writeVec(touch.position)}};
        writeFlag(item, "changed", touch.changed);
        if (touch.fromPen) {
            item["pen"] = writePen(touch.pen);
        }

        list.push_back(std::move(item));
    }

    return list;
}

void EmbeddedRecording::readTouches(const core::JsonReader& reader, Event& event) {
    reader.requireList();
    if (reader.size() > event.touches.size()) {
        reader.fail("at most 10 fingers");
    }

    for (std::size_t index = 0; index < reader.size(); ++index) {
        const core::JsonReader item = reader.item(index);
        item.requireObject({"id", "position", "changed", "pen"});
        TouchPoint& touch = event.touches[index];
        touch.id = readIdentifier(item.at("id"));
        touch.position = item.at("position").readVec2();
        item.readInto("changed", touch.changed);
        if (const std::optional<core::JsonReader> pen = item.find("pen")) {
            touch.fromPen = true;
            touch.pen = readPen(*pen);
        }
    }

    event.touchCount = reader.size();
}

core::Json EmbeddedRecording::writeEdit(const TextInput::Edit& edit) {
    return {{"field", edit.field}, {"revision", edit.revision}, {"text", edit.text}, {"selection", {edit.selectionStart, edit.selectionEnd}}, {"composition", {edit.compositionStart, edit.compositionEnd}}};
}

TextInput::Edit EmbeddedRecording::readEdit(const core::JsonReader& reader) {
    reader.requireObject({"field", "revision", "text", "selection", "composition"});
    // clang-format off
    const auto readRange = [](const core::JsonReader& range) {
        range.requireList();
        if (range.size() != 2) {
            range.fail("a list of 2 whole numbers");
        }

        return std::pair(range.item(0).readWhole<int>(), range.item(1).readWhole<int>());
    };
    // clang-format on

    const auto [selectionStart, selectionEnd] = readRange(reader.at("selection"));
    const auto [compositionStart, compositionEnd] = readRange(reader.at("composition"));
    return {.field = readIdentifier(reader.at("field")), .revision = readIdentifier(reader.at("revision")), .text = reader.at("text").readText(), .selectionStart = selectionStart, .selectionEnd = selectionEnd, .compositionStart = compositionStart, .compositionEnd = compositionEnd};
}

std::uint64_t EmbeddedRecording::readIdentifier(const core::JsonReader& reader) {
    if (!reader.getValue().is_number_unsigned()) {
        reader.fail("a whole number from 0");
    }

    return reader.getValue().get<std::uint64_t>();
}

core::Json EmbeddedRecording::writeVec(math::Vec2 value) {
    return core::Json::array({core::JsonNumber::fromFloat(value.x), core::JsonNumber::fromFloat(value.y)});
}

void EmbeddedRecording::writeVec(core::Json& object, std::string_view key, math::Vec2 value) {
    if (value != math::Vec2{}) {
        object[std::string(key)] = writeVec(value);
    }
}

void EmbeddedRecording::writeFlag(core::Json& object, std::string_view key, bool value) {
    if (value) {
        object[std::string(key)] = true;
    }
}

} // namespace haylen::platform
