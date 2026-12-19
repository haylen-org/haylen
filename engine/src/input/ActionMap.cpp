#include "haylen/input/ActionMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/input/ControlPath.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"

namespace haylen::input {

const std::array<std::pair<std::string_view, ActionMap::Action::Type>, 3> ActionMap::Action::kTypeNames{{{"button", Type::Button}, {"axis", Type::Axis}, {"vector", Type::Vector}}};

std::optional<ActionMap::Binding> ActionMap::Binding::parse(std::string_view text) {
    if (text.starts_with('<')) {
        Binding binding{.source = Source::Control};
        if (text.ends_with('+') || text.ends_with('-')) {
            binding.directed = true;
            binding.direction = text.back() == '+' ? 1.0F : -1.0F;
            text.remove_suffix(1);
        }

        if (!ControlPath::isPath(text)) {
            return std::nullopt;
        }

        binding.name = std::string(text);
        return binding;
    }

    const std::size_t separator = text.find(':');
    if (separator == std::string_view::npos) {
        return std::nullopt;
    }

    const std::string_view kind = text.substr(0, separator);
    std::string_view value = text.substr(separator + 1);
    Binding binding;

    if (kind == "key") {
        const std::optional<Key> found = Controls::keyFromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::Key;
        binding.key = *found;
        return binding;
    }

    if (kind == "mouse") {
        const std::optional<MouseButton> found = Controls::mouseButtonFromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::MouseButton;
        binding.mouseButton = *found;
        return binding;
    }

    if (kind == "button") {
        const std::optional<GamepadButton> found = Controls::gamepadButtonFromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::GamepadButton;
        binding.gamepadButton = *found;
        return binding;
    }

    if (kind == "axis") {
        if (value.empty() || (value.back() != '+' && value.back() != '-')) {
            return std::nullopt;
        }

        binding.direction = value.back() == '+' ? 1.0F : -1.0F;
        value.remove_suffix(1);
        const std::optional<GamepadAxis> found = Controls::gamepadAxisFromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::GamepadAxis;
        binding.gamepadAxis = *found;
        return binding;
    }

    if (kind == "stick") {
        if (value == "tilt") {
            binding.source = Source::TiltStick;
            return binding;
        }

        if (value != "left" && value != "right") {
            return std::nullopt;
        }

        binding.source = Source::GamepadStick;
        binding.rightStick = value == "right";
        return binding;
    }

    if (kind == "tilt") {
        if (value.size() != 2 || (value[0] != 'x' && value[0] != 'y') || (value[1] != '+' && value[1] != '-')) {
            return std::nullopt;
        }

        binding.source = Source::Tilt;
        binding.tiltY = value[0] == 'y';
        binding.direction = value[1] == '+' ? 1.0F : -1.0F;
        return binding;
    }

    if ((kind == "virtual" || kind == "virtualStick") && !value.empty()) {
        binding.source = kind == "virtual" ? Source::VirtualButton : Source::VirtualStick;
        binding.name = std::string(value);
        return binding;
    }

    return std::nullopt;
}

std::string ActionMap::Binding::toString() const {
    switch (source) {
    case Source::Key:
        return "key:" + std::string(Controls::keyName(key));
    case Source::MouseButton:
        return "mouse:" + std::string(Controls::mouseButtonName(mouseButton));
    case Source::GamepadButton:
        return "button:" + std::string(Controls::gamepadButtonName(gamepadButton));
    case Source::GamepadAxis:
        return "axis:" + std::string(Controls::gamepadAxisName(gamepadAxis)) + (direction > 0.0F ? "+" : "-");
    case Source::GamepadStick:
        return rightStick ? "stick:right" : "stick:left";
    case Source::Tilt:
        return std::string("tilt:") + (tiltY ? "y" : "x") + (direction > 0.0F ? "+" : "-");
    case Source::TiltStick:
        return "stick:tilt";
    case Source::VirtualButton:
        return "virtual:" + name;
    case Source::VirtualStick:
        return "virtualStick:" + name;
    case Source::Control:
        if (!directed) {
            return name;
        }

        return name + (direction > 0.0F ? "+" : "-");
    }

    return {};
}

bool ActionMap::Binding::isStick() const noexcept {
    const bool controlStick = source == Source::Control && !directed;
    return source == Source::GamepadStick || source == Source::TiltStick || source == Source::VirtualStick || controlStick;
}

// What stays under the dead zone reads as nothing, and what passes it stretches back over the whole range, so the binding still reaches its full value.
float ActionMap::Binding::modify(float value) const noexcept {
    const float magnitude = std::fabs(value);
    if (magnitude <= deadZone) {
        return 0.0F;
    }

    const float stretched = (magnitude - deadZone) / (1.0F - deadZone);
    return std::copysign(stretched, value) * scale;
}

math::Vec2 ActionMap::Binding::modify(math::Vec2 value) const noexcept {
    const float length = value.getLength();
    if (length <= deadZone) {
        return {};
    }

    const float stretched = (length - deadZone) / (1.0F - deadZone);
    math::Vec2 shaped = value * (stretched * scale / length);
    if (invertX) {
        shaped.x = -shaped.x;
    }

    if (invertY) {
        shaped.y = -shaped.y;
    }

    return shaped;
}

std::optional<ActionMap::Action::Type> ActionMap::Action::typeFromName(std::string_view text) noexcept {
    const auto found = std::ranges::find(kTypeNames, text, &std::pair<std::string_view, Type>::first);
    return found != kTypeNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view ActionMap::Action::typeName(Type value) noexcept {
    return std::ranges::find(kTypeNames, value, &std::pair<std::string_view, Type>::second)->first;
}

ActionMap::Action ActionMap::Action::fromJson(const core::Json& json) {
    core::JsonValidator::requireKnownKeys(json, {"name", "type", "bindings", "positive", "negative", "up", "down", "left", "right", "buffer"}, "an action");
    const auto nameField = json.find("name");
    const auto typeField = json.find("type");
    if (nameField == json.end() || !nameField->is_string() || typeField == json.end() || !typeField->is_string()) {
        throw std::invalid_argument("An action needs a name and a type.");
    }

    const std::optional<Type> actionType = typeFromName(typeField->get<std::string>());
    if (!actionType) {
        throw std::invalid_argument("The type of an action must be \"button\", \"axis\" or \"vector\", not \"" + typeField->get<std::string>() + "\".");
    }

    float buffer = 0.0F;
    if (const auto bufferField = json.find("buffer"); bufferField != json.end()) {
        if (!bufferField->is_number() || !std::isfinite(bufferField->get<double>()) || bufferField->get<double>() < 0.0) {
            throw std::invalid_argument("The buffer of an action must be a number of seconds from 0.");
        }

        buffer = core::JsonNumber::toFloat(*bufferField);
    }

    return {
        .name = nameField->get<std::string>(),
        .type = *actionType,
        .bindings = parseBindings(json, "bindings"),
        .positive = parseBindings(json, "positive"),
        .negative = parseBindings(json, "negative"),
        .up = parseBindings(json, "up"),
        .down = parseBindings(json, "down"),
        .left = parseBindings(json, "left"),
        .right = parseBindings(json, "right"),
        .buffer = buffer,
    };
}

core::Json ActionMap::Action::toJson() const {
    core::Json json = {{"name", name}, {"type", typeName(type)}};
    const std::pair<const char*, const std::vector<Binding>*> fields[] = {
        {"bindings", &bindings}, {"positive", &positive}, {"negative", &negative}, {"up", &up}, {"down", &down}, {"left", &left}, {"right", &right},
    };
    for (const auto& [field, list] : fields) {
        if (!list->empty()) {
            json[field] = saveBindings(*list);
        }
    }

    if (buffer > 0.0F) {
        json["buffer"] = core::JsonNumber::fromFloat(buffer);
    }

    return json;
}

bool ActionMap::isList(const core::Json& value) noexcept {
    return value.is_array() || (value.is_object() && value.empty());
}

std::vector<ActionMap::Binding> ActionMap::parseBindings(const core::Json& action, const char* field) {
    std::vector<Binding> bindings;
    const auto list = action.find(field);
    if (list == action.end()) {
        return bindings;
    }

    if (!isList(*list)) {
        throw std::invalid_argument(std::string("The \"") + field + "\" of an action must be a list of bindings.");
    }

    for (const core::Json& entry : *list) {
        bindings.push_back(parseBinding(entry));
    }

    return bindings;
}

// A binding is its text, or an object with the text in "binding" and its modifiers.
ActionMap::Binding ActionMap::parseBinding(const core::Json& entry) {
    const bool shaped = entry.is_object() && entry.contains("binding");
    const core::Json& text = shaped ? entry.at("binding") : entry;
    const std::string written = text.is_string() ? text.get<std::string>() : text.dump();
    std::optional<Binding> binding = text.is_string() ? Binding::parse(written) : std::nullopt;
    if (!binding) {
        throw std::invalid_argument("The input binding \"" + written + "\" is invalid. Use a binding such as \"key:space\", \"mouse:left\", \"button:south\", \"axis:leftX+\", \"stick:left\", \"tilt:x+\" or \"<wheel>/steer\".");
    }

    if (!shaped) {
        return *binding;
    }

    core::JsonValidator::requireKnownKeys(entry, {"binding", "deadZone", "scale", "invertX", "invertY"}, "an input binding");
    binding->deadZone = readModifier(entry, "deadZone", 0.0F, 0.0F, 0.99F);
    binding->scale = readModifier(entry, "scale", 1.0F, -100.0F, 100.0F);
    for (const auto& [key, flag] : {std::pair{"invertX", &binding->invertX}, std::pair{"invertY", &binding->invertY}}) {
        const auto field = entry.find(key);
        if (field == entry.end()) {
            continue;
        }

        if (!field->is_boolean()) {
            throw std::invalid_argument("The \"" + std::string(key) + "\" of the input binding \"" + written + "\" must be true or false.");
        }

        if (!binding->isStick()) {
            throw std::invalid_argument("Only a stick turns the sign of an axis, so the input binding \"" + written + "\" takes no \"" + std::string(key) + "\".");
        }

        *flag = field->get<bool>();
    }

    return *binding;
}

float ActionMap::readModifier(const core::Json& entry, const char* key, float fallback, float lowest, float highest) {
    const auto field = entry.find(key);
    if (field == entry.end()) {
        return fallback;
    }

    const bool valid = field->is_number() && std::isfinite(field->get<double>()) && field->get<double>() >= lowest && field->get<double>() <= highest;
    if (!valid) {
        throw std::invalid_argument("The \"" + std::string(key) + "\" of an input binding must be a number from " + core::Json(core::JsonNumber::fromFloat(lowest)).dump() + " to " + core::Json(core::JsonNumber::fromFloat(highest)).dump() + ".");
    }

    return core::JsonNumber::toFloat(*field);
}

core::Json ActionMap::saveBindings(const std::vector<Binding>& list) {
    core::Json saved = core::Json::array();
    for (const Binding& binding : list) {
        if (!binding.hasModifiers()) {
            saved.push_back(binding.toString());
            continue;
        }

        core::Json shaped = {{"binding", binding.toString()}};
        if (binding.deadZone != 0.0F) {
            shaped["deadZone"] = core::JsonNumber::fromFloat(binding.deadZone);
        }

        if (binding.scale != 1.0F) {
            shaped["scale"] = core::JsonNumber::fromFloat(binding.scale);
        }

        if (binding.invertX) {
            shaped["invertX"] = true;
        }

        if (binding.invertY) {
            shaped["invertY"] = true;
        }

        saved.push_back(std::move(shaped));
    }

    return saved;
}

void ActionMap::validate(const Action& action) {
    const bool axis = action.type == Action::Type::Axis;
    const bool vector = action.type == Action::Type::Vector;
    const std::tuple<const char*, const std::vector<Binding>*, bool> fields[] = {
        {"bindings", &action.bindings, !axis}, {"positive", &action.positive, axis}, {"negative", &action.negative, axis}, {"up", &action.up, vector}, {"down", &action.down, vector}, {"left", &action.left, vector}, {"right", &action.right, vector},
    };
    for (const auto& [field, list, read] : fields) {
        if (!read && !list->empty()) {
            throw std::invalid_argument("The " + std::string(Action::typeName(action.type)) + " action \"" + action.name + "\" does not read \"" + field + "\".");
        }
    }

    if (!vector) {
        return;
    }

    for (const Binding& binding : action.bindings) {
        if (!binding.isStick()) {
            throw std::invalid_argument("The vector action \"" + action.name + "\" takes only sticks in \"bindings\", not \"" + binding.toString() + "\".");
        }
    }
}

void ActionMap::load(const core::Json& document) {
    core::JsonValidator::requireKnownKeys(document, {"actions"}, "the action map");
    const auto list = document.find("actions");
    if (list == document.end() || !isList(*list)) {
        throw std::invalid_argument("The action map needs a list of actions.");
    }

    std::vector<State> loaded;
    for (const core::Json& entry : *list) {
        Action action = Action::fromJson(entry);
        validate(action);

        if (std::ranges::any_of(loaded, [&action](const State& state) { return state.action.name == action.name; })) {
            throw std::invalid_argument("The action name \"" + action.name + "\" is used by more than one action.");
        }

        loaded.push_back(State{.action = std::move(action)});
    }

    actions = std::move(loaded);
}

core::Json ActionMap::save() const {
    core::Json list = core::Json::array();
    for (const State& state : actions) {
        list.push_back(state.action.toJson());
    }

    return {{"actions", std::move(list)}};
}

void ActionMap::define(Action action) {
    validate(action);
    const auto existing = std::find_if(actions.begin(), actions.end(), [&action](const State& state) { return state.action.name == action.name; });
    if (existing != actions.end()) {
        *existing = State{.action = std::move(action)};
        return;
    }

    actions.push_back(State{.action = std::move(action)});
}

void ActionMap::remove(std::string_view name) {
    std::erase_if(actions, [name](const State& state) { return state.action.name == name; });
}

void ActionMap::clear() noexcept {
    actions.clear();
}

const ActionMap::Action* ActionMap::findAction(std::string_view name) const noexcept {
    const State* state = find(name);
    return state == nullptr ? nullptr : &state->action;
}

std::vector<std::string> ActionMap::getNames() const {
    std::vector<std::string> names;
    names.reserve(actions.size());
    for (const State& state : actions) {
        names.push_back(state.action.name);
    }

    return names;
}

void ActionMap::setPressThreshold(float value) {
    if (!(value > 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The press threshold must be above 0 and at most 1.");
    }

    pressThreshold = value;
}

void ActionMap::setDevices(Devices value) {
    if (value.gamepads == Devices::Gamepads::One && value.gamepad >= Input::kMaxGamepads) {
        throw std::invalid_argument("An action map reads one of the gamepads from 1 to " + std::to_string(Input::kMaxGamepads) + ".");
    }

    devices = std::move(value);
}

bool ActionMap::readsGamepad(std::size_t index) const noexcept {
    switch (devices.gamepads) {
    case Devices::Gamepads::Every:
        return index < Input::kMaxGamepads;
    case Devices::Gamepads::One:
        return index == devices.gamepad;
    case Devices::Gamepads::None:
        return false;
    }

    return false;
}

// The prefix of the virtual controls of the map goes in front of the name of the binding, in a buffer that keeps its room, so reading it allocates nothing after the first frame.
std::string_view ActionMap::getVirtualName(const Binding& binding) const noexcept {
    if (devices.virtualPrefix.empty()) {
        return binding.name;
    }

    virtualName.assign(devices.virtualPrefix).append(binding.name);
    return virtualName;
}

float ActionMap::getBindingValue(const Binding& binding, const Input& input, const VirtualInput& virtualInput) const noexcept {
    // clang-format off
    const auto anyGamepad = [&](auto&& read) {
        switch (devices.gamepads) {
        case Devices::Gamepads::One:
            return read(devices.gamepad);
        case Devices::Gamepads::None:
            return 0.0F;
        case Devices::Gamepads::Every:
            break;
        }

        float strongestValue = 0.0F;
        for (std::size_t index = 0; index < Input::kMaxGamepads; ++index) {
            strongestValue = std::max(strongestValue, read(index));
        }

        return strongestValue;
    };
    // clang-format on

    switch (binding.source) {
    case Binding::Source::Key:
        return devices.keyboard && !isKeyCaptured(binding.key) && (input.isKeyDown(binding.key) || input.isKeyPressed(binding.key)) ? 1.0F : 0.0F;
    case Binding::Source::MouseButton:
        return devices.mouse && !isMouseButtonCaptured(binding.mouseButton) && (input.isMouseDown(binding.mouseButton) || input.isMousePressed(binding.mouseButton)) ? 1.0F : 0.0F;
    case Binding::Source::GamepadButton:
        return anyGamepad([&](std::size_t index) { return input.isGamepadDown(index, binding.gamepadButton) && !isGamepadButtonCaptured(index, binding.gamepadButton) ? 1.0F : 0.0F; });
    case Binding::Source::GamepadAxis:
        return anyGamepad([&](std::size_t index) { return isGamepadAxisCaptured(index, binding.gamepadAxis) ? 0.0F : std::max(0.0F, input.getGamepadAxis(index, binding.gamepadAxis) * binding.direction); });
    case Binding::Source::Tilt: {
        const math::Vec2 tilt = getTilt(input);
        return std::max(0.0F, (binding.tiltY ? tilt.y : tilt.x) * binding.direction);
    }
    case Binding::Source::VirtualButton:
        return devices.virtualControls && virtualInput.isButtonDown(getVirtualName(binding)) ? 1.0F : 0.0F;
    case Binding::Source::Control: {
        const math::Vec4 control = getControl(binding, input);
        if (binding.directed) {
            return std::max(0.0F, control.x * binding.direction);
        }

        return std::sqrt(control.x * control.x + control.y * control.y + control.z * control.z);
    }
    case Binding::Source::GamepadStick:
    case Binding::Source::TiltStick:
    case Binding::Source::VirtualStick:
        return getBindingVector(binding, input, virtualInput).getLength();
    }

    return 0.0F;
}

// A control that no device of its layout has reads as at rest.
math::Vec4 ActionMap::getControl(const Binding& binding, const Input& input) noexcept {
    const std::optional<Input::ControlValue> control = input.findControl(binding.name);
    return control ? control->value : math::Vec4{};
}

math::Vec2 ActionMap::getBindingVector(const Binding& binding, const Input& input, const VirtualInput& virtualInput) const noexcept {
    if (binding.source == Binding::Source::VirtualStick) {
        return devices.virtualControls ? virtualInput.getStick(getVirtualName(binding)) : math::Vec2{};
    }

    if (binding.source == Binding::Source::TiltStick) {
        return getTilt(input);
    }

    if (binding.source == Binding::Source::Control) {
        const math::Vec4 control = getControl(binding, input);
        return {control.x, control.y};
    }

    if (binding.source != Binding::Source::GamepadStick || devices.gamepads == Devices::Gamepads::None) {
        return {};
    }

    if (devices.gamepads == Devices::Gamepads::One) {
        return isStickCaptured(devices.gamepad, binding.rightStick) ? math::Vec2{} : input.getGamepadStick(devices.gamepad, binding.rightStick);
    }

    math::Vec2 strongestStick{};
    for (std::size_t index = 0; index < Input::kMaxGamepads; ++index) {
        if (isStickCaptured(index, binding.rightStick)) {
            continue;
        }

        const math::Vec2 stick = input.getGamepadStick(index, binding.rightStick);
        if (stick.getLengthSquared() > strongestStick.getLengthSquared()) {
            strongestStick = stick;
        }
    }

    return strongestStick;
}

// Every gamepad the map reads leans on its own, and the one that leans the most moves the tilt.
math::Vec2 ActionMap::getTilt(const Input& input) const noexcept {
    if (devices.gamepads == Devices::Gamepads::One) {
        return input.getGamepadTilt(devices.gamepad);
    }

    if (devices.gamepads == Devices::Gamepads::None) {
        return {};
    }

    math::Vec2 strongest;
    for (std::size_t index = 0; index < Input::kMaxGamepads; ++index) {
        const math::Vec2 tilt = input.getGamepadTilt(index);
        if (tilt.getLengthSquared() > strongest.getLengthSquared()) {
            strongest = tilt;
        }
    }

    return strongest;
}

float ActionMap::getStrongest(const std::vector<Binding>& list, const Input& input, const VirtualInput& virtualInput) const noexcept {
    float result = 0.0F;
    for (const Binding& binding : list) {
        result = std::max(result, binding.modify(getBindingValue(binding, input, virtualInput)));
    }

    return result;
}

void ActionMap::update(const Input& input, const VirtualInput& virtualInput, bool blocked) {
    holdCaptured(input);

    for (State& state : actions) {
        const Action& action = state.action;
        const bool wasDown = state.down;

        switch (action.type) {
        case Action::Type::Button:
            state.value = getStrongest(action.bindings, input, virtualInput);
            state.vector = {};
            break;
        case Action::Type::Axis:
            state.value = std::clamp(getStrongest(action.positive, input, virtualInput) - getStrongest(action.negative, input, virtualInput), -1.0F, 1.0F);
            state.vector = {};
            break;
        case Action::Type::Vector: {
            math::Vec2 vector{
                getStrongest(action.right, input, virtualInput) - getStrongest(action.left, input, virtualInput),
                getStrongest(action.down, input, virtualInput) - getStrongest(action.up, input, virtualInput),
            };

            for (const Binding& binding : action.bindings) {
                vector += binding.modify(getBindingVector(binding, input, virtualInput));
            }

            state.vector = vector.clampedLength(1.0F);
            state.value = state.vector.getLength();
            break;
        }
        }

        // Blocked input reads as idle, and an action that is down meanwhile stays held, reading as up, until its bindings let go.
        const bool active = std::fabs(state.value) >= pressThreshold;
        state.held = active && (blocked || state.held);
        if (blocked || state.held) {
            state.value = 0.0F;
            state.vector = {};
        }

        state.down = active && !state.held;
        state.pressed = state.down && !wasDown;
        state.released = !state.down && wasDown;
        trackStepEdges(state, blocked);
    }
}

// Frames without a fixed step keep their edges for the next step, and a second press before any step collapses into the first one.
void ActionMap::trackStepEdges(State& state, bool blocked) noexcept {
    if (blocked) {
        state.pendingPress = false;
        state.pendingRelease = false;
        state.releaseAfterPress = false;
        state.buffered = false;
        return;
    }

    if (state.pressed) {
        if (state.releaseAfterPress) {
            state.pendingRelease = false;
            state.releaseAfterPress = false;
        }

        state.pendingPress = true;
        state.buffered = true;
        state.bufferStepped = false;
        state.bufferAge = 0.0F;
    }

    if (state.released) {
        state.pendingRelease = true;
        state.releaseAfterPress = state.pendingPress;
    }
}

void ActionMap::beginStep(float stepSeconds) noexcept {
    for (State& state : actions) {
        state.stepPressed = state.pendingPress;
        state.stepDown = state.down || state.pendingPress;
        if (state.pendingPress && state.releaseAfterPress) {
            state.stepReleased = false;
            state.releaseAfterPress = false;
        } else {
            state.stepReleased = state.pendingRelease;
            state.pendingRelease = false;
        }

        state.pendingPress = false;

        if (state.buffered && state.bufferStepped) {
            state.bufferAge += stepSeconds;
            state.buffered = state.bufferAge <= state.action.buffer + kBufferTolerance;
        }

        state.bufferStepped = state.buffered;
    }
}

// A press that starts while the UI captures its key or button stays captured until the key or button is up again, so the actions never see it, not even once the UI lets go. Every new press decides again, also one that follows a release within the same frame.
void ActionMap::holdCaptured(const Input& input) noexcept {
    for (std::size_t code = 0; code < Controls::kKeyCount; ++code) {
        const auto key = static_cast<Key>(code);
        if (input.isKeyPressed(key)) {
            capturedKeys.set(code, capture.keyboard || capture.keys.test(code));
        } else if (!input.isKeyDown(key)) {
            capturedKeys.reset(code);
        }
    }

    for (std::size_t code = 0; code < Controls::kMouseButtonCount; ++code) {
        const auto button = static_cast<MouseButton>(code);
        if (input.isMousePressed(button)) {
            capturedMouseButtons.set(code, input.isPointerCaptured());
        } else if (!input.isMouseDown(button)) {
            capturedMouseButtons.reset(code);
        }
    }

    for (std::size_t index = 0; index < Input::kMaxGamepads; ++index) {
        for (std::size_t code = 0; code < Controls::kGamepadButtonCount; ++code) {
            const auto button = static_cast<GamepadButton>(code);
            if (input.isGamepadPressed(index, button)) {
                capturedButtons[index].set(code, capture.buttons.test(code) && capture.gamepads.test(index));
            } else if (!input.isGamepadDown(index, button)) {
                capturedButtons[index].reset(code);
            }
        }

        for (std::size_t code = 0; code < Controls::kGamepadAxisCount; ++code) {
            const bool leaning = std::fabs(input.getGamepadAxis(index, static_cast<GamepadAxis>(code))) >= pressThreshold;
            if (leaning && !leaningAxes[index].test(code) && capture.axes.test(code) && capture.gamepads.test(index)) {
                capturedAxes[index].set(code);
            } else if (!leaning) {
                capturedAxes[index].reset(code);
            }

            leaningAxes[index].set(code, leaning);
        }
    }
}

bool ActionMap::isKeyCaptured(Key key) const noexcept {
    const auto code = static_cast<std::size_t>(key);
    return code < Controls::kKeyCount && capturedKeys.test(code);
}

bool ActionMap::isMouseButtonCaptured(MouseButton button) const noexcept {
    const auto code = static_cast<std::size_t>(button);
    return code < Controls::kMouseButtonCount && capturedMouseButtons.test(code);
}

bool ActionMap::isGamepadButtonCaptured(std::size_t index, GamepadButton button) const noexcept {
    const auto code = static_cast<std::size_t>(button);
    return index < Input::kMaxGamepads && code < Controls::kGamepadButtonCount && capturedButtons[index].test(code);
}

bool ActionMap::isGamepadAxisCaptured(std::size_t index, GamepadAxis axis) const noexcept {
    const auto code = static_cast<std::size_t>(axis);
    return index < Input::kMaxGamepads && code < Controls::kGamepadAxisCount && capturedAxes[index].test(code);
}

bool ActionMap::isStickCaptured(std::size_t index, bool right) const noexcept {
    return isGamepadAxisCaptured(index, right ? GamepadAxis::RightX : GamepadAxis::LeftX) || isGamepadAxisCaptured(index, right ? GamepadAxis::RightY : GamepadAxis::LeftY);
}

const ActionMap::State* ActionMap::find(std::string_view name) const noexcept {
    const auto found = std::find_if(actions.begin(), actions.end(), [name](const State& state) { return state.action.name == name; });
    return found == actions.end() ? nullptr : &*found;
}

bool ActionMap::isDown(std::string_view name) const noexcept {
    const State* state = find(name);
    return state != nullptr && state->down;
}

bool ActionMap::isPressed(std::string_view name) const noexcept {
    const State* state = find(name);
    return state != nullptr && state->pressed;
}

bool ActionMap::isReleased(std::string_view name) const noexcept {
    const State* state = find(name);
    return state != nullptr && state->released;
}

float ActionMap::getValue(std::string_view name) const noexcept {
    const State* state = find(name);
    return state == nullptr ? 0.0F : state->value;
}

math::Vec2 ActionMap::getVector(std::string_view name) const noexcept {
    const State* state = find(name);
    return state == nullptr ? math::Vec2{} : state->vector;
}

bool ActionMap::isStepPressed(std::string_view name) const noexcept {
    const State* state = find(name);
    return state != nullptr && state->stepPressed;
}

bool ActionMap::isStepReleased(std::string_view name) const noexcept {
    const State* state = find(name);
    return state != nullptr && state->stepReleased;
}

bool ActionMap::isStepDown(std::string_view name) const noexcept {
    const State* state = find(name);
    return state != nullptr && state->stepDown;
}

bool ActionMap::consumePress(std::string_view name) noexcept {
    const auto found = std::find_if(actions.begin(), actions.end(), [name](const State& state) { return state.action.name == name; });
    return found != actions.end() && std::exchange(found->buffered, false);
}

} // namespace haylen::input
