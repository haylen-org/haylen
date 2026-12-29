#include "haylen/input/ActionMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/input/ControlPath.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Playback.hpp"
#include "haylen/input/Recording.hpp"
#include "haylen/input/Triggers.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::input {

void ActionMap::describe(core::TypeBuilder<ActionMap>& type) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    type.name("ActionMap");
    type.property<&ActionMap::getFacing, &ActionMap::setFacing>("facing", {.flags = inspected});
    type.property<&ActionMap::isFrozen, &ActionMap::setFrozen>("frozen", {.flags = inspected});
    type.property<&ActionMap::getPressThreshold, &ActionMap::setPressThreshold>("pressThreshold", {.flags = inspected});
}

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

    const std::optional<Prefix> prefix = core::EnumNames<Prefix>::fromName(text.substr(0, separator));
    std::string_view value = text.substr(separator + 1);
    if (!prefix) {
        return std::nullopt;
    }

    Binding binding;
    switch (*prefix) {
    case Prefix::Key: {
        const std::optional<Key> found = core::EnumNames<input::Key>::fromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::Key;
        binding.key = *found;
        return binding;
    }
    case Prefix::Mouse: {
        const std::optional<MouseButton> found = core::EnumNames<input::MouseButton>::fromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::MouseButton;
        binding.mouseButton = *found;
        return binding;
    }
    case Prefix::Button: {
        const std::optional<GamepadButton> found = core::EnumNames<input::GamepadButton>::fromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::GamepadButton;
        binding.gamepadButton = *found;
        return binding;
    }
    case Prefix::Axis: {
        if (value.empty() || (value.back() != '+' && value.back() != '-')) {
            return std::nullopt;
        }

        binding.direction = value.back() == '+' ? 1.0F : -1.0F;
        value.remove_suffix(1);
        const std::optional<GamepadAxis> found = core::EnumNames<input::GamepadAxis>::fromName(value);
        if (!found) {
            return std::nullopt;
        }

        binding.source = Source::GamepadAxis;
        binding.gamepadAxis = *found;
        return binding;
    }
    case Prefix::Stick: {
        const std::optional<Stick> stick = core::EnumNames<Stick>::fromName(value);
        if (!stick) {
            return std::nullopt;
        }

        binding.source = *stick == Stick::Tilt ? Source::TiltStick : Source::GamepadStick;
        binding.gamepadStick = *stick == Stick::Right ? GamepadStick::Right : GamepadStick::Left;
        return binding;
    }
    case Prefix::Tilt:
        if (value.size() != 2 || (value[0] != 'x' && value[0] != 'y') || (value[1] != '+' && value[1] != '-')) {
            return std::nullopt;
        }

        binding.source = Source::Tilt;
        binding.tiltY = value[0] == 'y';
        binding.direction = value[1] == '+' ? 1.0F : -1.0F;
        return binding;
    case Prefix::Rotary: {
        const std::optional<Turn> turn = core::EnumNames<Turn>::fromName(value);
        if (!turn) {
            return std::nullopt;
        }

        binding.source = Source::Rotary;
        binding.direction = *turn == Turn::Clockwise ? 1.0F : -1.0F;
        return binding;
    }
    case Prefix::Virtual:
    case Prefix::VirtualStick:
        if (value.empty()) {
            return std::nullopt;
        }

        binding.source = *prefix == Prefix::Virtual ? Source::VirtualButton : Source::VirtualStick;
        binding.name = std::string(value);
        return binding;
    }

    return std::nullopt;
}

ActionMap::Binding ActionMap::Binding::require(std::string_view text) {
    std::optional<Binding> binding = parse(text);
    if (!binding) {
        throw std::invalid_argument("The input binding \"" + std::string(text) + "\" is invalid. Use a binding such as \"key:space\", \"mouse:left\", \"button:south\", \"axis:leftX+\", \"stick:left\", \"tilt:x+\", \"rotary:clockwise\" or \"<wheel>/steer\".");
    }

    return *binding;
}

std::string ActionMap::Binding::toString() const {
    switch (source) {
    case Source::Key:
        return write(Prefix::Key, core::EnumNames<input::Key>::name(key));
    case Source::MouseButton:
        return write(Prefix::Mouse, core::EnumNames<input::MouseButton>::name(mouseButton));
    case Source::GamepadButton:
        return write(Prefix::Button, core::EnumNames<input::GamepadButton>::name(gamepadButton));
    case Source::GamepadAxis:
        return write(Prefix::Axis, core::EnumNames<input::GamepadAxis>::name(gamepadAxis)) + (direction > 0.0F ? "+" : "-");
    case Source::GamepadStick:
        return write(Prefix::Stick, core::EnumNames<GamepadStick>::name(gamepadStick));
    case Source::Tilt:
        return write(Prefix::Tilt, tiltY ? "y" : "x") + (direction > 0.0F ? "+" : "-");
    case Source::TiltStick:
        return write(Prefix::Stick, core::EnumNames<Stick>::name(Stick::Tilt));
    case Source::Rotary:
        return write(Prefix::Rotary, core::EnumNames<Turn>::name(direction > 0.0F ? Turn::Clockwise : Turn::CounterClockwise));
    case Source::VirtualButton:
        return write(Prefix::Virtual, name);
    case Source::VirtualStick:
        return write(Prefix::VirtualStick, name);
    case Source::Control:
        if (!directed) {
            return name;
        }

        return name + (direction > 0.0F ? "+" : "-");
    }

    return {};
}

std::string ActionMap::Binding::write(Prefix prefix, std::string_view value) {
    return std::string(core::EnumNames<Prefix>::name(prefix)) + ":" + std::string(value);
}

bool ActionMap::Binding::isStick() const noexcept {
    const bool controlStick = source == Source::Control && !directed;
    return source == Source::GamepadStick || source == Source::TiltStick || source == Source::VirtualStick || controlStick;
}

float ActionMap::Binding::shape(float magnitude) const noexcept {
    if (magnitude <= deadZone) {
        return 0.0F;
    }

    const float stretched = (magnitude - deadZone) / (1.0F - deadZone - outerDeadZone);
    const float limited = outerDeadZone > 0.0F ? std::min(stretched, 1.0F) : stretched;
    return curve == 1.0F ? limited : math::Math::pow(limited, curve);
}

// The direction is measured from the nearest axis, up to the diagonal at an eighth of a turn, which stays where it is.
math::Vec2 ActionMap::Binding::snapToAxes(math::Vec2 value) const noexcept {
    const bool level = std::fabs(value.x) >= std::fabs(value.y);
    const float along = level ? value.x : value.y;
    const float across = level ? value.y : value.x;
    const float length = value.getLength();
    const float angle = math::Math::atan2(std::fabs(across), std::fabs(along));

    float snappedAlong = std::copysign(length, along);
    float snappedAcross = 0.0F;
    if (angle > angularDeadZone) {
        constexpr float diagonal = math::Math::kPi * 0.25F;
        const float stretched = (angle - angularDeadZone) / (diagonal - angularDeadZone) * diagonal;
        snappedAlong = std::copysign(math::Math::cos(stretched) * length, along);
        snappedAcross = std::copysign(math::Math::sin(stretched) * length, across);
    }

    return level ? math::Vec2{snappedAlong, snappedAcross} : math::Vec2{snappedAcross, snappedAlong};
}

float ActionMap::Binding::modify(float value) const noexcept {
    return std::copysign(shape(std::fabs(value)), value) * scale;
}

math::Vec2 ActionMap::Binding::modify(math::Vec2 value) const noexcept {
    const float length = value.getLength();
    const float share = shape(length);
    if (share == 0.0F) {
        return {};
    }

    const math::Vec2 aimed = angularDeadZone > 0.0F ? snapToAxes(value) : value;
    math::Vec2 shaped = aimed * (share * scale / length);
    if (invertX) {
        shaped.x = -shaped.x;
    }

    if (invertY) {
        shaped.y = -shaped.y;
    }

    return shaped;
}

// A hold, a tap and a double tap take their seconds above 0, a chord takes the actions that must be down with it, and a sequence takes the actions it presses in order, the seconds from 0 that they fit in and its priority.
ActionMap::Trigger ActionMap::Trigger::fromJson(const core::Json& json) {
    core::JsonValidator::requireKnownKeys(json, {"type", "seconds", "actions", "priority"}, "the trigger of an action");
    const auto typeField = json.find("type");
    if (typeField != json.end() && typeField->is_string() && Triggers::isAddedName(typeField->get<std::string>())) {
        return fromAddedJson(json, typeField->get<std::string>());
    }

    const std::optional<Type> type = typeField != json.end() && typeField->is_string() ? core::EnumNames<Type>::fromName(typeField->get<std::string>()) : std::nullopt;
    if (!type) {
        throw std::invalid_argument("The type of a trigger must be \"press\", \"release\", \"hold\", \"tap\", \"doubleTap\", \"chord\", \"sequence\" or the name of a trigger that a plugin adds, such as \"fighting.charge\".");
    }

    Trigger result{.type = *type};
    const bool timed = *type == Type::Hold || *type == Type::Tap || *type == Type::DoubleTap;
    const bool sequence = *type == Type::Sequence;
    const auto secondsField = json.find("seconds");
    if (timed || sequence) {
        const bool number = secondsField != json.end() && secondsField->is_number() && std::isfinite(secondsField->get<double>());
        const double lowest = sequence ? 0.0 : std::numeric_limits<double>::min();
        if (!number || secondsField->get<double>() < lowest) {
            throw std::invalid_argument(sequence ? "A \"sequence\" trigger needs \"seconds\", a number from 0 that its presses fit in." : "A \"" + std::string(core::EnumNames<Type>::name(*type)) + "\" trigger needs \"seconds\", a number above 0.");
        }

        result.seconds = core::JsonNumber::toFloat(*secondsField);
    } else if (secondsField != json.end()) {
        throw std::invalid_argument("A \"" + std::string(core::EnumNames<Type>::name(*type)) + "\" trigger takes no \"seconds\".");
    }

    const auto priorityField = json.find("priority");
    if (priorityField != json.end()) {
        if (!sequence) {
            throw std::invalid_argument("Only a \"sequence\" trigger takes \"priority\".");
        }

        const std::optional<std::int64_t> priority = core::JsonNumber::toWhole(*priorityField);
        if (!priority || !std::in_range<int>(*priority)) {
            throw std::invalid_argument("The priority of a \"sequence\" trigger must be a whole number.");
        }

        result.priority = static_cast<int>(*priority);
    }

    const auto actionsField = json.find("actions");
    if (*type != Type::Chord && !sequence) {
        if (actionsField != json.end()) {
            throw std::invalid_argument("Only a \"chord\" and a \"sequence\" trigger take \"actions\".");
        }

        return result;
    }

    const bool named = actionsField != json.end() && actionsField->is_array() && !actionsField->empty() && std::ranges::all_of(*actionsField, [](const core::Json& entry) { return entry.is_string(); });
    if (!named) {
        throw std::invalid_argument(sequence ? "A \"sequence\" trigger needs \"actions\", a list of the names of the actions that it presses in order." : "A \"chord\" trigger needs \"actions\", a list of the names of the actions that are down with it.");
    }

    for (const core::Json& entry : *actionsField) {
        result.actions.push_back(entry.get<std::string>());
    }

    return result;
}

// A trigger of a plugin takes its seconds from 0, which it reads as it likes, and nothing that only the triggers of the engine take.
ActionMap::Trigger ActionMap::Trigger::fromAddedJson(const core::Json& json, std::string name) {
    if (json.contains("actions") || json.contains("priority")) {
        throw std::invalid_argument("The trigger \"" + name + "\" of a plugin takes no \"actions\" and no \"priority\".");
    }

    Trigger result{.name = std::move(name)};
    const auto secondsField = json.find("seconds");
    if (secondsField == json.end()) {
        return result;
    }

    if (!secondsField->is_number() || !std::isfinite(secondsField->get<double>()) || secondsField->get<double>() < 0.0) {
        throw std::invalid_argument("The \"seconds\" of the trigger \"" + result.name + "\" must be a number from 0.");
    }

    result.seconds = core::JsonNumber::toFloat(*secondsField);
    return result;
}

core::Json ActionMap::Trigger::toJson() const {
    core::Json json = {{"type", name.empty() ? std::string(core::EnumNames<Type>::name(type)) : name}};
    if (seconds > 0.0F || type == Type::Sequence) {
        json["seconds"] = core::JsonNumber::fromFloat(seconds);
    }

    if (!actions.empty()) {
        json["actions"] = actions;
    }

    if (priority != 0) {
        json["priority"] = priority;
    }

    return json;
}

ActionMap::Action ActionMap::Action::fromJson(const core::Json& json) {
    core::JsonValidator::requireKnownKeys(json, {"name", "type", "bindings", "positive", "negative", "up", "down", "left", "right", "buffer", "trigger", "context"}, "an action");
    const auto nameField = json.find("name");
    const auto typeField = json.find("type");
    if (nameField == json.end() || !nameField->is_string() || typeField == json.end() || !typeField->is_string()) {
        throw std::invalid_argument("An action needs a name and a type.");
    }

    const std::optional<Type> actionType = core::EnumNames<Type>::fromName(typeField->get<std::string>());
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

    const auto triggerField = json.find("trigger");
    if (triggerField != json.end() && !triggerField->is_object()) {
        throw std::invalid_argument("The trigger of an action must be an object, such as {\"type\": \"hold\", \"seconds\": 0.5}.");
    }

    const auto contextField = json.find("context");
    if (contextField != json.end() && (!contextField->is_string() || contextField->get<std::string>().empty())) {
        throw std::invalid_argument("The context of an action must be the name of a context of the map.");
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
        .trigger = triggerField != json.end() ? Trigger::fromJson(*triggerField) : Trigger{},
        .context = contextField != json.end() ? contextField->get<std::string>() : std::string(),
    };
}

core::Json ActionMap::Action::toJson() const {
    core::Json json = {{"name", name}, {"type", core::EnumNames<Type>::name(type)}};
    const std::array<const std::vector<Binding>*, 7> lists = getLists();
    for (std::size_t index = 0; index < lists.size(); ++index) {
        if (!lists[index]->empty()) {
            json[std::string(kListKeys[index])] = saveBindings(*lists[index]);
        }
    }

    if (buffer > 0.0F) {
        json["buffer"] = core::JsonNumber::fromFloat(buffer);
    }

    if (trigger.type != Trigger::Type::Press || !trigger.name.empty()) {
        json["trigger"] = trigger.toJson();
    }

    if (!context.empty()) {
        json["context"] = context;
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

// A binding is its text, or an object with the text in `binding` and its modifiers.
ActionMap::Binding ActionMap::parseBinding(const core::Json& entry) {
    const bool shaped = entry.is_object() && entry.contains("binding");
    const core::Json& text = shaped ? entry.at("binding") : entry;
    const std::string written = text.is_string() ? text.get<std::string>() : text.dump();
    Binding binding = Binding::require(written);
    if (!shaped) {
        return binding;
    }

    core::JsonValidator::requireKnownKeys(entry, {"binding", "deadZone", "outerDeadZone", "angularDeadZone", "curve", "scale", "invertX", "invertY"}, "an input binding");
    binding.deadZone = readModifier(entry, "deadZone", 0.0F, 0.0F, 0.99F);
    binding.outerDeadZone = readModifier(entry, "outerDeadZone", 0.0F, 0.0F, 0.99F);
    if (binding.deadZone + binding.outerDeadZone >= 1.0F) {
        throw std::invalid_argument("The \"deadZone\" and the \"outerDeadZone\" of the input binding \"" + written + "\" must add up to less than 1.");
    }

    binding.angularDeadZone = readModifier(entry, "angularDeadZone", 0.0F, 0.0F, 0.78F);
    if (entry.contains("angularDeadZone") && !binding.isStick()) {
        throw std::invalid_argument("Only a stick has a direction, so the input binding \"" + written + "\" takes no \"angularDeadZone\".");
    }

    binding.curve = readModifier(entry, "curve", 1.0F, 0.1F, 10.0F);
    binding.scale = readModifier(entry, "scale", 1.0F, -100.0F, 100.0F);
    for (const auto& [key, flag] : {std::pair{"invertX", &binding.invertX}, std::pair{"invertY", &binding.invertY}}) {
        const auto field = entry.find(key);
        if (field == entry.end()) {
            continue;
        }

        if (!field->is_boolean()) {
            throw std::invalid_argument("The \"" + std::string(key) + "\" of the input binding \"" + written + "\" must be true or false.");
        }

        if (!binding.isStick()) {
            throw std::invalid_argument("Only a stick turns the sign of an axis, so the input binding \"" + written + "\" takes no \"" + std::string(key) + "\".");
        }

        *flag = field->get<bool>();
    }

    return binding;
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

void ActionMap::saveModifier(core::Json& entry, const char* key, float value, float fallback) {
    if (value != fallback) {
        entry[key] = core::JsonNumber::fromFloat(value);
    }
}

core::Json ActionMap::saveBindings(const std::vector<Binding>& list) {
    core::Json saved = core::Json::array();
    for (const Binding& binding : list) {
        if (!binding.hasModifiers()) {
            saved.push_back(binding.toString());
            continue;
        }

        core::Json shaped = {{"binding", binding.toString()}};
        saveModifier(shaped, "deadZone", binding.deadZone, 0.0F);
        saveModifier(shaped, "outerDeadZone", binding.outerDeadZone, 0.0F);
        saveModifier(shaped, "angularDeadZone", binding.angularDeadZone, 0.0F);
        saveModifier(shaped, "curve", binding.curve, 1.0F);
        saveModifier(shaped, "scale", binding.scale, 1.0F);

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
    const auto fields = std::to_array<std::tuple<const char*, const std::vector<Binding>*, bool>>({
        {"bindings", &action.bindings, !axis},
        {"positive", &action.positive, axis},
        {"negative", &action.negative, axis},
        {"up", &action.up, vector},
        {"down", &action.down, vector},
        {"left", &action.left, vector},
        {"right", &action.right, vector},
    });
    for (const auto& [field, list, read] : fields) {
        if (!read && !list->empty()) {
            throw std::invalid_argument("The " + std::string(core::EnumNames<Action::Type>::name(action.type)) + " action \"" + action.name + "\" does not read \"" + field + "\".");
        }
    }

    if (action.type != Action::Type::Button && (action.trigger.type != Trigger::Type::Press || !action.trigger.name.empty())) {
        throw std::invalid_argument("Only a button action takes a trigger, so the " + std::string(core::EnumNames<Action::Type>::name(action.type)) + " action \"" + action.name + "\" takes none.");
    }

    const bool sequence = action.trigger.type == Trigger::Type::Sequence;
    if (std::ranges::find(action.trigger.actions, action.name) != action.trigger.actions.end()) {
        throw std::invalid_argument(sequence ? "The sequence of the action \"" + action.name + "\" names the action itself. Name the actions that it presses in order." : "The chord of the action \"" + action.name + "\" names the action itself. Name the other actions that are down with it.");
    }

    if (sequence && !action.bindings.empty()) {
        throw std::invalid_argument("The sequence action \"" + action.name + "\" takes no bindings, since the actions it names press it.");
    }

    if (action.trigger.actions.size() > Trigger::kMaxSequence) {
        throw std::invalid_argument("The trigger of the action \"" + action.name + "\" names more than " + std::to_string(Trigger::kMaxSequence) + " actions.");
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

// The contexts of the document come before its actions, which name them.
void ActionMap::load(const core::Json& document) {
    core::JsonValidator::requireKnownKeys(document, {"actions", "contexts", "directions"}, "the action map");
    const auto list = document.find("actions");
    if (list == document.end() || !isList(*list)) {
        throw std::invalid_argument("The action map needs a list of actions.");
    }

    std::vector<Context> declared;
    if (const auto contextList = document.find("contexts"); contextList != document.end()) {
        if (!isList(*contextList)) {
            throw std::invalid_argument("The contexts of the action map must be a list, such as [{\"name\": \"driving\", \"priority\": 10}].");
        }

        for (const core::Json& entry : *contextList) {
            Context context = readContext(entry);
            if (std::ranges::find(declared, context.name, &Context::name) != declared.end()) {
                throw std::invalid_argument("The context name \"" + context.name + "\" is used by more than one context.");
            }

            declared.push_back(std::move(context));
        }
    }

    std::optional<Directions> declaredDirections;
    if (const auto directionsField = document.find("directions"); directionsField != document.end()) {
        declaredDirections = readDirections(*directionsField);
    }

    std::vector<State> loaded;
    for (const core::Json& entry : *list) {
        Action action = Action::fromJson(entry);
        validate(action);
        if (!action.context.empty() && std::ranges::find(declared, action.context, &Context::name) == declared.end()) {
            throw std::invalid_argument("The action \"" + action.name + "\" belongs to the context \"" + action.context + "\", which the action map does not declare in \"contexts\".");
        }

        if (std::ranges::any_of(loaded, [&action](const State& state) { return state.action.name == action.name; })) {
            throw std::invalid_argument("The action name \"" + action.name + "\" is used by more than one action.");
        }

        loaded.push_back(State{.action = std::move(action)});
    }

    contexts = std::move(declared);
    actions = std::move(loaded);
    directions = std::move(declaredDirections);
    refreshContexts();
    refreshSequences();
}

ActionMap::Directions ActionMap::readDirections(const core::Json& entry) {
    const auto back = entry.find("back");
    const auto forward = entry.find("forward");
    const bool named = back != entry.end() && back->is_string() && forward != entry.end() && forward->is_string();
    if (!named || entry.size() != 2) {
        throw std::invalid_argument("The directions of the action map name the \"back\" and the \"forward\" actions, such as {\"back\": \"left\", \"forward\": \"right\"}.");
    }

    return {.back = back->get<std::string>(), .forward = forward->get<std::string>()};
}

void ActionMap::setDirections(std::optional<Directions> value) {
    if (value && (value->back.empty() || value->forward.empty() || value->back == value->forward)) {
        throw std::invalid_argument("The directions of the action map name two different actions, the back and the forward one.");
    }

    directions = std::move(value);
    refreshSequences();
}

ActionMap::Context ActionMap::readContext(const core::Json& entry) {
    core::JsonValidator::requireKnownKeys(entry, {"name", "priority", "enabled"}, "a context of the action map");
    const auto name = entry.find("name");
    if (name == entry.end() || !name->is_string() || name->get<std::string>().empty()) {
        throw std::invalid_argument("A context of the action map needs a name.");
    }

    Context context{.name = name->get<std::string>()};
    if (const auto priority = entry.find("priority"); priority != entry.end()) {
        const std::optional<std::int64_t> number = core::JsonNumber::toWhole(*priority);
        if (!number || !std::in_range<int>(*number)) {
            throw std::invalid_argument("The priority of the context \"" + context.name + "\" must be a whole number.");
        }

        context.priority = static_cast<int>(*number);
    }

    if (const auto enabled = entry.find("enabled"); enabled != entry.end()) {
        if (!enabled->is_boolean()) {
            throw std::invalid_argument("The \"enabled\" of the context \"" + context.name + "\" must be true or false.");
        }

        context.enabled = enabled->get<bool>();
    }

    return context;
}

core::Json ActionMap::save() const {
    core::Json list = core::Json::array();
    for (const State& state : actions) {
        list.push_back(state.action.toJson());
    }

    core::Json document = {{"actions", std::move(list)}};
    if (directions) {
        document["directions"] = {{"back", directions->back}, {"forward", directions->forward}};
    }

    if (!contexts.empty()) {
        core::Json saved = core::Json::array();
        for (const Context& context : contexts) {
            saved.push_back({{"name", context.name}, {"priority", context.priority}, {"enabled", context.enabled}});
        }

        document["contexts"] = std::move(saved);
    }

    return document;
}

void ActionMap::define(Action action) {
    validate(action);
    requireContext(action);
    const auto existing = std::find_if(actions.begin(), actions.end(), [&action](const State& state) { return state.action.name == action.name; });
    if (existing != actions.end()) {
        *existing = State{.action = std::move(action)};
    } else {
        actions.push_back(State{.action = std::move(action)});
    }

    refreshContexts();
    refreshSequences();
}

void ActionMap::remove(std::string_view name) {
    std::erase_if(actions, [name](const State& state) { return state.action.name == name; });
    refreshContexts();
    refreshSequences();
}

void ActionMap::clear() noexcept {
    actions.clear();
    contexts.clear();
    directions.reset();
    backAction = kNoAction;
    forwardAction = kNoAction;
    presses.clear();
    playedActions.clear();
}

std::size_t ActionMap::findIndex(std::string_view name) const noexcept {
    const auto found = std::ranges::find(actions, name, [](const State& state) -> std::string_view { return state.action.name; });
    return found != actions.end() ? static_cast<std::size_t>(found - actions.begin()) : kNoAction;
}

// Resolves the names that the sequences, the directions and the recording that plays give the actions into their places, which a change of the actions moves, so the typed presses start over.
void ActionMap::refreshSequences() {
    presses.clear();
    backAction = directions ? findIndex(directions->back) : kNoAction;
    forwardAction = directions ? findIndex(directions->forward) : kNoAction;
    for (State& state : actions) {
        state.sequenced = false;
        state.played = false;
        state.steps.clear();
    }

    for (State& state : actions) {
        if (state.action.trigger.type != Trigger::Type::Sequence) {
            continue;
        }

        for (const std::string& name : state.action.trigger.actions) {
            const std::size_t index = findIndex(name);
            state.steps.push_back(index);
            if (index != kNoAction) {
                actions[index].sequenced = true;
            }
        }
    }

    for (const std::size_t direction : {backAction, forwardAction}) {
        if (direction != kNoAction) {
            actions[direction].sequenced = true;
        }
    }

    playedActions.clear();
    if (!playback) {
        return;
    }

    for (const std::string& button : playback->getRecording().getHeader().buttons) {
        const std::size_t index = findIndex(button);
        playedActions.push_back(index);
        if (index != kNoAction) {
            actions[index].played = true;
        }
    }
}

void ActionMap::play(std::shared_ptr<const Playback> value, std::size_t player) {
    if (player >= value->getRecording().getHeader().players) {
        throw std::invalid_argument("The input recording has no player " + std::to_string(player + 1) + ".");
    }

    stop();
    playback = std::move(value);
    playedPlayer = player;
    refreshSequences();
    for (State& state : actions) {
        if (state.played) {
            state.pendingPress = false;
            state.pendingRelease = false;
            state.releaseAfterPress = false;
            state.buffered = false;
        }
    }
}

void ActionMap::stop() noexcept {
    for (State& state : actions) {
        state.settling = state.settling || state.played;
        state.played = false;
    }

    playback.reset();
    playedActions.clear();
    playedMask = 0;
}

void ActionMap::setContext(Context value) {
    if (value.name.empty()) {
        throw std::invalid_argument("A context of the action map needs a name.");
    }

    const auto existing = std::ranges::find(contexts, value.name, &Context::name);
    if (existing != contexts.end()) {
        *existing = std::move(value);
    } else {
        contexts.push_back(std::move(value));
    }

    refreshContexts();
}

void ActionMap::removeContext(std::string_view name) {
    const auto user = std::ranges::find(actions, name, [](const State& state) -> std::string_view { return state.action.context; });
    if (user != actions.end()) {
        throw std::invalid_argument("The context \"" + std::string(name) + "\" still holds the action \"" + user->action.name + "\". Remove its actions first.");
    }

    std::erase_if(contexts, [name](const Context& context) { return context.name == name; });
}

void ActionMap::requireContext(const Action& action) const {
    if (!action.context.empty() && findContext(action.context) == nullptr) {
        throw std::invalid_argument("The action \"" + action.name + "\" belongs to the context \"" + action.context + "\", which the action map does not have. Add it with \"setContext\" first.");
    }
}

const ActionMap::Context* ActionMap::findContext(std::string_view name) const noexcept {
    const auto found = std::ranges::find(contexts, name, &Context::name);
    return found != contexts.end() ? &*found : nullptr;
}

// A binding reads its control only while no action of an enabled context of a higher priority binds the same control. An action whose controls change hands, or whose context turns on or off, settles: it reads as up until its bindings let go, so a held key never presses it. A new action takes what is held at once.
void ActionMap::refreshContexts() {
    for (State& state : actions) {
        const bool enabled = isEnabled(state.action);
        const int priority = getPriority(state.action);
        std::vector<std::uint8_t> shadowed;
        for (const std::vector<Binding>* list : state.action.getLists()) {
            for (const Binding& binding : *list) {
                shadowed.push_back(isTaken(binding, priority) ? 1 : 0);
            }
        }

        const bool handedOver = state.shadowed.size() == shadowed.size() && state.shadowed != shadowed;
        state.settling = state.settling || enabled != state.enabled || handedOver;
        state.enabled = enabled;
        state.shadowed = std::move(shadowed);
    }
}

int ActionMap::getPriority(const Action& action) const noexcept {
    const Context* context = findContext(action.context);
    return context != nullptr ? context->priority : 0;
}

bool ActionMap::isEnabled(const Action& action) const noexcept {
    const Context* context = findContext(action.context);
    return context == nullptr || context->enabled;
}

bool ActionMap::isTaken(const Binding& binding, int priority) const noexcept {
    for (const State& other : actions) {
        if (!isEnabled(other.action) || getPriority(other.action) <= priority) {
            continue;
        }

        for (const std::vector<Binding>* list : other.action.getLists()) {
            for (const Binding& taker : *list) {
                if (overlaps(binding, taker)) {
                    return true;
                }
            }
        }
    }

    return false;
}

// Two bindings overlap when they read the same control: the same key or button, the same virtual control, a stick and an axis of it, or one direction of an axis and the whole axis.
bool ActionMap::overlaps(const Binding& first, const Binding& second) noexcept {
    using Source = Binding::Source;
    if (first.source == Source::GamepadStick && second.source == Source::GamepadAxis) {
        return overlaps(second, first);
    }

    if ((first.source == Source::TiltStick && second.source == Source::Tilt) || (first.source == Source::Tilt && second.source == Source::TiltStick)) {
        return true;
    }

    const bool directions = first.isStick() || second.isStick() || first.direction == second.direction;
    switch (first.source) {
    case Source::Key:
        return second.source == Source::Key && first.key == second.key;
    case Source::MouseButton:
        return second.source == Source::MouseButton && first.mouseButton == second.mouseButton;
    case Source::GamepadButton:
        return second.source == Source::GamepadButton && first.gamepadButton == second.gamepadButton;
    case Source::GamepadAxis:
        if (second.source == Source::GamepadStick) {
            const std::optional<GamepadStick> stick = getStickOfAxis(first.gamepadAxis);
            return stick && *stick == second.gamepadStick;
        }

        return second.source == Source::GamepadAxis && first.gamepadAxis == second.gamepadAxis && directions;
    case Source::GamepadStick:
        return second.source == Source::GamepadStick && first.gamepadStick == second.gamepadStick;
    case Source::Tilt:
        return second.source == Source::Tilt && first.tiltY == second.tiltY && directions;
    case Source::TiltStick:
        return second.source == Source::TiltStick;
    case Source::Rotary:
        return second.source == Source::Rotary && first.direction == second.direction;
    case Source::VirtualButton:
    case Source::VirtualStick:
        return second.source == first.source && first.name == second.name;
    case Source::Control:
        return second.source == Source::Control && first.name == second.name && directions;
    }

    return false;
}

// Whether the axis belongs to the right stick, or nothing for a trigger.
std::optional<GamepadStick> ActionMap::getStickOfAxis(GamepadAxis axis) noexcept {
    switch (axis) {
    case GamepadAxis::LeftX:
    case GamepadAxis::LeftY:
        return GamepadStick::Left;
    case GamepadAxis::RightX:
    case GamepadAxis::RightY:
        return GamepadStick::Right;
    case GamepadAxis::LeftTrigger:
    case GamepadAxis::RightTrigger:
        return std::nullopt;
    }

    return std::nullopt;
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
        return anyGamepad([&](std::size_t index) { return (input.isGamepadDown(index, binding.gamepadButton) || input.isGamepadPressed(index, binding.gamepadButton)) && !isGamepadButtonCaptured(index, binding.gamepadButton) ? 1.0F : 0.0F; });
    case Binding::Source::GamepadAxis:
        return anyGamepad([&](std::size_t index) { return isGamepadAxisCaptured(index, binding.gamepadAxis) ? 0.0F : std::max(0.0F, input.getGamepadAxis(index, binding.gamepadAxis) * binding.direction); });
    case Binding::Source::Tilt: {
        const math::Vec2 tilt = getTilt(input);
        return std::max(0.0F, (binding.tiltY ? tilt.y : tilt.x) * binding.direction);
    }
    case Binding::Source::Rotary:
        return std::clamp(input.getRotary() * binding.direction, 0.0F, 1.0F);
    case Binding::Source::VirtualButton:
        return devices.virtualControls && (virtualInput.isButtonDown(getVirtualName(binding)) || virtualInput.isButtonPressed(getVirtualName(binding))) ? 1.0F : 0.0F;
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
        return isStickCaptured(devices.gamepad, binding.gamepadStick) ? math::Vec2{} : input.getGamepadStick(devices.gamepad, binding.gamepadStick);
    }

    math::Vec2 strongestStick{};
    for (std::size_t index = 0; index < Input::kMaxGamepads; ++index) {
        if (isStickCaptured(index, binding.gamepadStick)) {
            continue;
        }

        const math::Vec2 stick = input.getGamepadStick(index, binding.gamepadStick);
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

float ActionMap::getStrongest(const std::vector<Binding>& list, const std::uint8_t* shadowed, const ActionSources::Source* source, const Input& input, const VirtualInput& virtualInput) const noexcept {
    float result = 0.0F;
    for (std::size_t index = 0; index < list.size(); ++index) {
        if (shadowed[index] == 0 && !isStoodIn(list[index], source)) {
            result = std::max(result, list[index].modify(getBindingValue(list[index], input, virtualInput)));
        }
    }

    return result;
}

// A source of the action stands in for its bindings to the controls of its layouts, such as `<xrRightHand>/trigger`.
bool ActionMap::isStoodIn(const Binding& binding, const ActionSources::Source* source) noexcept {
    if (source == nullptr || binding.source != Binding::Source::Control || !binding.name.starts_with('<')) {
        return false;
    }

    const std::size_t end = binding.name.find('>');
    return end != std::string::npos && ActionSources::standsIn(*source, std::string_view(binding.name).substr(1, end - 1));
}

ActionMap::Grip ActionMap::readGrip(const State& state, const ActionSources::Source* source, const Input& input, const VirtualInput& virtualInput) const noexcept {
    const bool sourced = source != nullptr && std::max(std::fabs(source->value), source->vector.getLength()) >= pressThreshold;
    if (sourced) {
        return Grip::Held;
    }

    Grip grip = Grip::None;
    std::size_t place = 0;
    for (const std::vector<Binding>* list : state.action.getLists()) {
        for (const Binding& binding : *list) {
            const bool reads = state.shadowed[place++] == 0 && !isStoodIn(binding, source);
            if (reads && std::fabs(binding.modify(getBindingValue(binding, input, virtualInput))) >= pressThreshold) {
                grip = join(grip, getGrip(binding, input, virtualInput));
            }
        }
    }

    return grip;
}

// Only the keys and the buttons tell their presses, so everything else that holds the action holds it since before.
ActionMap::Grip ActionMap::getGrip(const Binding& binding, const Input& input, const VirtualInput& virtualInput) const noexcept {
    switch (binding.source) {
    case Binding::Source::Key:
        return toGrip(input.isKeyPressed(binding.key), input.isKeyReleased(binding.key), input.isKeyDown(binding.key));
    case Binding::Source::MouseButton:
        return toGrip(input.isMousePressed(binding.mouseButton), input.isMouseReleased(binding.mouseButton), input.isMouseDown(binding.mouseButton));
    case Binding::Source::VirtualButton: {
        const std::string_view name = getVirtualName(binding);
        return toGrip(virtualInput.isButtonPressed(name), virtualInput.isButtonReleased(name), virtualInput.isButtonDown(name));
    }
    case Binding::Source::GamepadButton:
        break;
    default:
        return Grip::Held;
    }

    Grip grip = Grip::None;
    for (std::size_t index = 0; index < Input::kMaxGamepads; ++index) {
        const bool wentDown = input.isGamepadPressed(index, binding.gamepadButton);
        const bool down = input.isGamepadDown(index, binding.gamepadButton);
        const bool holds = wentDown || down;
        if (holds && readsGamepad(index) && !isGamepadButtonCaptured(index, binding.gamepadButton)) {
            grip = join(grip, toGrip(wentDown, input.isGamepadReleased(index, binding.gamepadButton), down));
        }
    }

    return grip;
}

ActionMap::Grip ActionMap::toGrip(bool wentDown, bool wentUp, bool down) noexcept {
    if (!wentDown) {
        return Grip::Held;
    }

    if (!down) {
        return Grip::Passed;
    }

    return wentUp ? Grip::Again : Grip::Fresh;
}

// Two controls that hold the action in different ways, neither of them since before, pressed it one after the other.
ActionMap::Grip ActionMap::join(Grip left, Grip right) noexcept {
    if (left == right || right == Grip::None) {
        return left;
    }

    if (left == Grip::None) {
        return right;
    }

    return left == Grip::Held || right == Grip::Held ? Grip::Held : Grip::Again;
}

// The chords read the actions they name in the same frame, so they update after every other action.
void ActionMap::update(const Input& input, const VirtualInput& virtualInput, bool blocked) {
    holdCaptured(input);
    for (const bool chords : {false, true}) {
        for (State& state : actions) {
            if ((state.action.trigger.type == Trigger::Type::Chord) == chords) {
                updateAction(state, input, virtualInput, blocked);
            }
        }
    }

    collectEdges();
}

core::Connection ActionMap::on(ActionEvent event, Listener listener, core::Lifetime owner) {
    core::Signal<const Edge&>& signal = event == ActionEvent::Pressed ? pressed : released;
    return signal.connect(std::move(listener), {.owner = std::move(owner)});
}

void ActionMap::collectEdges() {
    edgeCount = 0;
    if (pressed.empty() && released.empty()) {
        return;
    }

    // An action that was let go and pressed again tells its release first.
    for (const State& state : actions) {
        if (state.released) {
            addEdge(state, ActionEvent::Released);
        }

        if (state.pressed) {
            addEdge(state, ActionEvent::Pressed);
        }
    }
}

// The release of an action that is down again reads nothing, since the value belongs to the new press.
void ActionMap::addEdge(const State& state, ActionEvent event) {
    if (edgeCount == edges.size()) {
        edges.emplace_back();
    }

    const bool passed = event == ActionEvent::Released && state.pressed;
    Edge& edge = edges[edgeCount];
    edge.event = event;
    edge.action = state.action.name;
    edge.value = passed ? 0.0F : state.value;
    edge.vector = passed ? math::Vec2{} : state.vector;
    ++edgeCount;
}

std::vector<std::exception_ptr> ActionMap::notify() {
    core::FailureList failures;
    const std::size_t count = std::exchange(edgeCount, 0);
    for (std::size_t index = 0; index < count; ++index) {
        const Edge& edge = edges[index];
        core::Signal<const Edge&>& signal = edge.event == ActionEvent::Pressed ? pressed : released;
        failures.add(signal.emitCollecting(edge));
    }

    return failures.take();
}

void ActionMap::removeListeners() noexcept {
    pressed.clear();
    released.clear();
}

// The lists of the action read in the order of `Action::getLists`, each binding with its flag of `State::shadowed`.
void ActionMap::updateAction(State& state, const Input& input, const VirtualInput& virtualInput, bool blocked) {
    const Action& action = state.action;
    const std::array<const std::vector<Binding>*, 7> lists = action.getLists();
    std::array<const std::uint8_t*, 7> shadows{};
    const std::uint8_t* next = state.shadowed.data();
    for (std::size_t index = 0; index < lists.size(); ++index) {
        shadows[index] = next;
        next += lists[index]->size();
    }

    // A source of the action reads with the bindings that it does not stand in for.
    const ActionSources::Source* source = input.getActionSources().find(action.name);
    const float sourceValue = source != nullptr ? source->value : 0.0F;
    const math::Vec2 sourceVector = source != nullptr ? source->vector : math::Vec2{};
    const bool wasDown = state.down;
    switch (action.type) {
    case Action::Type::Button:
        state.value = std::max(getStrongest(action.bindings, shadows[0], source, input, virtualInput), sourceValue);
        state.vector = {};
        break;
    case Action::Type::Axis: {
        const float positive = getStrongest(action.positive, shadows[1], source, input, virtualInput);
        const float negative = getStrongest(action.negative, shadows[2], source, input, virtualInput);
        state.value = std::clamp(positive - negative + sourceValue, -1.0F, 1.0F);
        state.vector = {};
        break;
    }
    case Action::Type::Vector: {
        math::Vec2 vector{
            getStrongest(action.right, shadows[6], source, input, virtualInput) - getStrongest(action.left, shadows[5], source, input, virtualInput),
            getStrongest(action.down, shadows[4], source, input, virtualInput) - getStrongest(action.up, shadows[3], source, input, virtualInput),
        };

        for (std::size_t index = 0; index < action.bindings.size(); ++index) {
            if (shadows[0][index] == 0 && !isStoodIn(action.bindings[index], source)) {
                vector += action.bindings[index].modify(getBindingVector(action.bindings[index], input, virtualInput));
            }
        }

        vector += sourceVector;
        state.vector = vector.clampedLength(1.0F);
        state.value = state.vector.getLength();
        break;
    }
    }

    // Blocked input, a disabled context and an action that a recording plays read as idle, and an action that is down meanwhile, or whose controls changed hands, stays held, reading as up, until its bindings let go. An action that settles while its bindings are up has nothing to wait for, so its next press reads, and bindings that were let go and pressed again have waited.
    const bool active = state.enabled && !state.played && std::fabs(state.value) >= pressThreshold;
    const Grip grip = active ? readGrip(state, source, input, virtualInput) : Grip::None;
    const bool passed = std::exchange(state.passed, grip == Grip::Passed);
    const bool again = grip == Grip::Again || grip == Grip::Passed || (grip == Grip::Fresh && passed);
    const bool settling = std::exchange(state.settling, false);
    state.held = active && (blocked || ((state.held || settling) && !again));
    // Bindings that are cut off did not let go, so no trigger presses the action for them.
    const bool cut = blocked || state.held || state.played || !state.enabled;
    if (cut) {
        state.value = 0.0F;
        state.vector = {};
    }

    const bool bound = active && !state.held;
    const bool triggered = applyTrigger(state, bound, again, input);
    state.down = triggered && !cut;
    // A trigger other than a press reads 0 until it presses the action, and a press that fires as the bindings let go, or by a trigger of a plugin, reads 1.
    const Trigger::Type rule = action.trigger.type;
    const bool added = !action.trigger.name.empty();
    if ((rule != Trigger::Type::Press || added) && !state.down) {
        state.value = 0.0F;
    } else if (rule == Trigger::Type::Release || rule == Trigger::Type::Tap || added) {
        state.value = 1.0F;
    }

    // A release and a tap last one frame, so each one that follows another in the next frame is a press of its own.
    const bool momentary = !added && (rule == Trigger::Type::Release || rule == Trigger::Type::Tap);
    const bool repeated = state.down && wasDown && (again || momentary);
    state.pressed = state.down && (!wasDown || repeated);
    state.released = wasDown && (!state.down || repeated);
    trackStepEdges(state, blocked);
}

// Turns whether the bindings are down into whether the action is down. Bindings that were let go and pressed again end one press and begin the next in the same update. The bindings count the seconds they stay down, a double tap counts the seconds since the first tap, and a trigger of a plugin decides with the number it keeps for the action.
bool ActionMap::applyTrigger(State& state, bool bound, bool again, const Input& input) const {
    const Trigger& rule = state.action.trigger;
    const float seconds = input.getFrameSeconds();
    const bool wasBound = std::exchange(state.bound, bound);
    const bool began = bound && (!wasBound || again);
    const bool ended = wasBound && (!bound || again);
    const float lasted = state.boundSeconds;
    if (bound) {
        state.boundSeconds = began ? 0.0F : state.boundSeconds + seconds;
    }

    if (!rule.name.empty()) {
        const Triggers::Trigger* added = input.getTriggers().find(rule.name);
        if (added == nullptr) {
            throw std::runtime_error("The action \"" + state.action.name + "\" takes the trigger \"" + rule.name + "\", which no plugin adds now. Keep the plugin that adds it, or give the action another trigger.");
        }

        const Triggers::Press press = (*added)({.action = state.action.name, .bound = bound, .boundSeconds = state.boundSeconds, .frameSeconds = seconds, .seconds = rule.seconds, .memory = state.triggerMemory});
        state.triggerMemory = press.memory;
        return press.down;
    }

    switch (rule.type) {
    case Trigger::Type::Press:
        return bound;
    case Trigger::Type::Release:
        return ended;
    case Trigger::Type::Hold:
        return bound && state.boundSeconds >= rule.seconds;
    case Trigger::Type::Tap:
        return ended && lasted <= rule.seconds;
    case Trigger::Type::DoubleTap:
        state.sinceTap += seconds;
        if (began) {
            state.doubled = state.tapped && state.sinceTap <= rule.seconds;
            state.tapped = !state.doubled;
            state.sinceTap = 0.0F;
        }

        state.doubled = state.doubled && bound;
        return state.doubled;
    case Trigger::Type::Chord:
        return bound && std::ranges::all_of(rule.actions, [this](const std::string& name) { return isDown(name); });
    case Trigger::Type::Sequence:
        return false;
    }

    return false;
}

// Frames without a fixed step keep their edges for the next step, and a second press before any step collapses into the first one.
void ActionMap::trackStepEdges(State& state, bool blocked) noexcept {
    if (state.played) {
        return;
    }

    if (blocked) {
        state.pendingPress = false;
        state.pendingRelease = false;
        state.releaseAfterPress = false;
        state.buffered = false;
        return;
    }

    // An action that did both in one frame was let go before it was pressed.
    if (state.released) {
        state.pendingRelease = true;
        state.releaseAfterPress = state.pendingPress;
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
}

// The step state of a sequence and of a played action comes from the sequences and the recording, which press them for one step that the next step releases.
void ActionMap::beginStep(float stepSeconds) noexcept {
    stepTime += stepSeconds;
    for (State& state : actions) {
        const bool aging = !frozen || state.action.buffer <= 0.0F;
        if (state.buffered && state.bufferStepped && aging) {
            state.bufferAge += stepSeconds;
            state.buffered = state.bufferAge <= state.action.buffer + kBufferTolerance;
        }

        state.bufferStepped = state.buffered;

        if (state.played || state.action.trigger.type == Trigger::Type::Sequence) {
            state.stepReleased = state.stepDown;
            state.stepPressed = false;
            state.stepDown = false;
            continue;
        }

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
    }

    playStep();
    typeSequences();
}

void ActionMap::playStep() noexcept {
    if (!playback) {
        return;
    }

    const std::uint32_t mask = playback->getMask(playedPlayer);
    for (std::size_t button = 0; button < playedActions.size(); ++button) {
        if (playedActions[button] == kNoAction) {
            continue;
        }

        State& state = actions[playedActions[button]];
        const std::uint32_t bit = 1U << button;
        const bool down = (mask & bit) != 0;
        const bool wasDown = (playedMask & bit) != 0;
        state.stepDown = down;
        state.stepPressed = down && !wasDown;
        state.stepReleased = !down && wasDown;
        if (state.stepPressed) {
            state.buffered = true;
            state.bufferStepped = true;
            state.bufferAge = 0.0F;
        }
    }

    playedMask = mask;
}

// Every press of an action that a sequence names joins the typed presses in the order of the map, and each sequence it completes clears them. The sequence of the highest priority of the step presses its action and takes the buffered presses of the actions it names.
void ActionMap::typeSequences() noexcept {
    std::size_t best = kNoAction;
    for (std::size_t index = 0; index < actions.size(); ++index) {
        if (!actions[index].sequenced || !actions[index].stepPressed) {
            continue;
        }

        presses.push({.action = index, .time = stepTime});
        bool completed = false;
        for (std::size_t candidate = 0; candidate < actions.size(); ++candidate) {
            const State& sequence = actions[candidate];
            if (sequence.action.trigger.type != Trigger::Type::Sequence || !sequence.enabled || !completes(sequence)) {
                continue;
            }

            completed = true;
            if (best == kNoAction || sequence.action.trigger.priority > actions[best].action.trigger.priority) {
                best = candidate;
            }
        }

        if (completed) {
            presses.clear();
        }
    }

    if (best == kNoAction) {
        return;
    }

    State& winner = actions[best];
    winner.stepPressed = true;
    winner.stepDown = true;
    winner.buffered = true;
    winner.bufferStepped = true;
    winner.bufferAge = 0.0F;
    for (const std::size_t step : winner.steps) {
        const std::size_t taken = resolveStep(step);
        if (taken != kNoAction) {
            actions[taken].buffered = false;
        }
    }
}

// The typed presses end with the steps of the sequence, the first and the last of them within its seconds.
bool ActionMap::completes(const State& sequence) const noexcept {
    const std::size_t length = sequence.steps.size();
    if (length == 0 || presses.size() < length) {
        return false;
    }

    const std::size_t first = presses.size() - length;
    for (std::size_t index = 0; index < length; ++index) {
        if (presses[first + index].action != resolveStep(sequence.steps[index])) {
            return false;
        }
    }

    const double span = presses.back().time - presses[first].time;
    return span <= static_cast<double>(sequence.action.trigger.seconds) + static_cast<double>(kBufferTolerance);
}

std::size_t ActionMap::resolveStep(std::size_t action) const noexcept {
    if (facing > 0 || action == kNoAction) {
        return action;
    }

    if (action == backAction) {
        return forwardAction;
    }

    return action == forwardAction ? backAction : action;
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

bool ActionMap::isStickCaptured(std::size_t index, GamepadStick stick) const noexcept {
    const bool right = stick == GamepadStick::Right;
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

ActionMap::Reading ActionMap::read(std::string_view name) const noexcept {
    const State* state = find(name);
    return state == nullptr ? Reading{.action = name} : toReading(*state);
}

ActionMap::Reading ActionMap::readAt(std::size_t index) const {
    return toReading(actions.at(index));
}

ActionMap::Reading ActionMap::toReading(const State& state) noexcept {
    return {
        .action = state.action.name,
        .down = state.down,
        .pressed = state.pressed,
        .released = state.released,
        .value = state.value,
        .vector = state.vector,
        .stepDown = state.stepDown,
        .stepPressed = state.stepPressed,
        .stepReleased = state.stepReleased,
    };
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
