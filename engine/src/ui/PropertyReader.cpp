#include "haylen/ui/PropertyReader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/SimilarName.hpp"

namespace haylen::ui {

PropertyReader::PropertyReader(const core::Json& values, std::string_view componentKind, std::vector<std::string_view>& usedKeys) : properties(values), kind(componentKind), used(&usedKeys) {
    if (!values.is_object()) {
        throw std::invalid_argument("The properties of " + describeKind(kind) + " must be an object.");
    }
}

PropertyReader::PropertyReader(std::string_view componentKind, std::string_view changedProperty) noexcept : properties(getNoValues()), kind(componentKind), changed(changedProperty) {}

PropertyReader::~PropertyReader() {
    if (used != nullptr) {
        used->clear();
    }
}

const core::Json& PropertyReader::getNoValues() noexcept {
    static const core::Json values;
    return values;
}

bool PropertyReader::isList(const core::Json& value) noexcept {
    return value.is_array() || (value.is_object() && value.empty());
}

bool PropertyReader::has(std::string_view key) const {
    return (!changed.empty() && key == changed) || properties.contains(key);
}

const core::Json* PropertyReader::take(std::string_view key, Invalidation what) {
    const auto found = properties.find(key);
    if (found == properties.end()) {
        return nullptr;
    }

    used->push_back(found.key());
    invalidation |= what;
    return &*found;
}

void PropertyReader::fail(std::string_view key, std::string_view problem) const {
    throw std::invalid_argument(describeProperty(getQualifiedName(key)) + " " + std::string(problem) + ".");
}

void PropertyReader::requireKeys(std::string_view key, const core::Json& value, std::initializer_list<std::string_view> known) const {
    for (const auto& [name, item] : value.items()) {
        if (std::ranges::find(known, std::string_view(name)) == known.end()) {
            throw std::invalid_argument(std::format("{} has the unknown key \"{}\".{}", describeProperty(getQualifiedName(key)), name, core::SimilarName::ask(name, known)));
        }
    }
}

std::string PropertyReader::getQualifiedName(std::string_view key) const {
    return std::string(kind) + "." + std::string(key);
}

std::string PropertyReader::describeProperty(std::string_view path) {
    return "The " + nameProperty(path);
}

std::string PropertyReader::nameProperty(std::string_view path) {
    const std::size_t dot = path.find('.');
    return "property \"" + std::string(path.substr(dot + 1)) + "\" of " + describeKind(path.substr(0, dot));
}

std::string PropertyReader::describeKind(std::string_view componentKind) {
    const bool vowel = !componentKind.empty() && std::string_view("aeiou").find(componentKind.front()) != std::string_view::npos;
    return (vowel ? "an \"" : "a \"") + std::string(componentKind) + "\"";
}

template <typename Number> std::string PropertyReader::describeRange(Number minimum, Number maximum) {
    if (maximum == std::numeric_limits<Number>::max()) {
        return "must be at least " + describeNumber(static_cast<double>(minimum));
    }

    return "must be from " + describeNumber(static_cast<double>(minimum)) + " to " + describeNumber(static_cast<double>(maximum));
}

// A bound reads with its digits, such as 1000000 instead of 1e+06, and at the precision of a float, which holds the bounds of most properties.
std::string PropertyReader::describeNumber(double number) {
    if (number == std::trunc(number) && std::fabs(number) < kLongestDigits) {
        return std::format("{:.0f}", number);
    }

    return std::format("{}", static_cast<float>(number));
}

void PropertyReader::read(std::string_view key, Invalidation what, bool& out) {
    if (const core::Json* value = take(key, what)) {
        if (!value->is_boolean()) {
            fail(key, "must be \"true\" or \"false\"");
        }

        out = value->get<bool>();
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, std::string& out) {
    if (const core::Json* value = take(key, what)) {
        if (!value->is_string()) {
            fail(key, "must be a string");
        }

        out = value->get<std::string>();
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, float& out, float minimum, float maximum) {
    if (const core::Json* value = take(key, what)) {
        if (!value->is_number() || !std::isfinite(value->get<double>())) {
            fail(key, "must be a number");
        }

        const auto number = core::JsonNumber::toFloat(*value);
        if (number < minimum || number > maximum) {
            fail(key, describeRange(minimum, maximum));
        }

        out = number;
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, double& out, double minimum, double maximum) {
    if (const core::Json* value = take(key, what)) {
        if (!value->is_number() || !std::isfinite(value->get<double>())) {
            fail(key, "must be a number");
        }

        const auto number = value->get<double>();
        if (number < minimum || number > maximum) {
            fail(key, describeRange(minimum, maximum));
        }

        out = number;
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, int& out, int minimum, int maximum) {
    if (const core::Json* value = take(key, what)) {
        if (!value->is_number() || std::trunc(value->get<double>()) != value->get<double>()) {
            fail(key, "must be a whole number");
        }

        const auto number = value->get<double>();
        if (number < minimum || number > maximum) {
            fail(key, describeRange(minimum, maximum));
        }

        out = static_cast<int>(number);
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, std::optional<int>& out, int minimum, int maximum) {
    if (!has(key)) {
        return;
    }

    int value = 0;
    read(key, what, value, minimum, maximum);
    out = value;
}

void PropertyReader::read(std::string_view key, Invalidation what, std::optional<float>& out, float minimum, float maximum) {
    if (!has(key)) {
        return;
    }

    float value = 0.0F;
    read(key, what, value, minimum, maximum);
    out = value;
}

void PropertyReader::read(std::string_view key, Invalidation what, std::optional<math::Color>& out) {
    if (!has(key)) {
        return;
    }

    math::Color value;
    read(key, what, value);
    out = value;
}

void PropertyReader::read(std::string_view key, Invalidation what, math::Color& out) {
    if (const core::Json* value = take(key, what)) {
        const std::optional<math::Color> color = value->is_string() ? math::Color::parse(value->get<std::string>()) : std::nullopt;
        if (!color) {
            fail(key, "must be a color such as \"#FF2E7D32\"");
        }

        out = *color;
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, TextValue& out) {
    if (const core::Json* value = take(key, what)) {
        TextValue::read(*value, getQualifiedName(key), out);
    }
}

void PropertyReader::read(std::string_view key, Invalidation what, DirectionalInsets& out, Sign sign) {
    const core::Json* value = take(key, what);
    if (value == nullptr) {
        return;
    }

    const std::string_view problem = sign == Sign::Any ? "must be one, two or four numbers, or an object of sides such as \"top\" and \"start\"" : "must be one, two or four non-negative numbers, or an object of sides such as \"top\" and \"start\"";
    if (value->is_object()) {
        out = readSides(key, *value, sign);
        return;
    }

    std::vector<float> sides;
    if (value->is_number()) {
        sides.assign(4, core::JsonNumber::toFloat(*value));
    } else if (value->is_array() && (value->size() == 2 || value->size() == 4)) {
        for (const core::Json& side : *value) {
            sides.push_back(side.is_number() ? core::JsonNumber::toFloat(side) : std::numeric_limits<float>::quiet_NaN());
        }
    }

    if (sides.empty() || !std::ranges::all_of(sides, [sign](float side) { return isSide(side, sign); })) {
        fail(key, problem);
    }

    const math::Insets insets = sides.size() == 2 ? math::Insets{.left = sides[1], .top = sides[0], .right = sides[1], .bottom = sides[0]} : math::Insets{.left = sides[3], .top = sides[0], .right = sides[1], .bottom = sides[2]};
    out = DirectionalInsets::physical(insets);
}

// A side of its own overrides the axis that holds it, whatever the order of the keys, and the sides of one object are either physical or logical.
DirectionalInsets PropertyReader::readSides(std::string_view key, const core::Json& sides, Sign sign) const {
    std::optional<float> top;
    std::optional<float> bottom;
    std::optional<float> left;
    std::optional<float> right;
    std::optional<float> start;
    std::optional<float> end;
    std::optional<float> horizontal;
    std::optional<float> vertical;
    const std::array<std::pair<std::string_view, std::optional<float>*>, 8> names{{
        {"top", &top},
        {"bottom", &bottom},
        {"left", &left},
        {"right", &right},
        {"start", &start},
        {"end", &end},
        {"horizontal", &horizontal},
        {"vertical", &vertical},
    }};

    for (const auto& [name, side] : sides.items()) {
        const auto found = std::ranges::find(names, std::string_view(name), &std::pair<std::string_view, std::optional<float>*>::first);
        if (found == names.end()) {
            fail(key, "has no side \"" + name + "\", and takes \"top\", \"bottom\", \"left\", \"right\", \"start\", \"end\", \"horizontal\" and \"vertical\"");
        }

        const float distance = side.is_number() ? core::JsonNumber::toFloat(side) : std::numeric_limits<float>::quiet_NaN();
        if (!isSide(distance, sign)) {
            fail(key, sign == Sign::Any ? "must hold a number for each side" : "must hold a non-negative number for each side");
        }

        *found->second = distance;
    }

    const bool physical = left.has_value() || right.has_value();
    const bool logical = start.has_value() || end.has_value();
    if (physical && logical) {
        fail(key, "takes either \"left\" and \"right\" or \"start\" and \"end\", never both");
    }

    const std::optional<float> first = logical ? start : left;
    const std::optional<float> second = logical ? end : right;
    return DirectionalInsets::fromSides(top ? top : vertical, bottom ? bottom : vertical, first ? first : horizontal, second ? second : horizontal, logical);
}

bool PropertyReader::isSide(float side, Sign sign) noexcept {
    return std::isfinite(side) && (sign == Sign::Any || side >= 0.0F);
}

void PropertyReader::read(std::string_view key, Invalidation what, std::optional<text::Gradient>& out) {
    const core::Json* value = take(key, what);
    if (value == nullptr) {
        return;
    }

    if (!value->is_object() || value->contains("colors") == value->contains("stops")) {
        fail(key, "must be a table with \"colors\" or \"stops\" and an optional \"angle\", such as {colors = {\"#FFFFE9A0\", \"#FFC8861E\"}}");
    }

    requireKeys(key, *value, {"colors", "stops", "angle"});

    const bool paired = value->contains("stops");
    const core::Json& list = value->at(paired ? "stops" : "colors");
    if (!list.is_array() || list.empty() || list.size() > text::Gradient::kMaxStops) {
        fail(key, "holds from 1 to 4 colors");
    }

    std::vector<text::Gradient::Stop> stops;
    for (std::size_t index = 0; index < list.size(); ++index) {
        const bool pair = list[index].is_array() && list[index].size() == 2 && list[index][0].is_number();
        const core::Json& entry = paired && pair ? list[index][1] : list[index];
        const std::optional<math::Color> color = entry.is_string() ? math::Color::parse(entry.get<std::string>()) : std::nullopt;
        if (!color || (paired && !pair)) {
            fail(key, paired ? "lists its stops as pairs of an offset and a color, such as {0, \"#FFFFE9A0\"}" : "lists its colors as strings such as \"#FFFFE9A0\"");
        }

        const float spread = list.size() > 1 ? static_cast<float>(index) / static_cast<float>(list.size() - 1) : 0.0F;
        stops.push_back({.offset = paired ? list[index][0].get<float>() : spread, .color = *color});
    }

    const bool inRange = std::ranges::all_of(stops, [](const text::Gradient::Stop& stop) { return stop.offset >= 0.0F && stop.offset <= 1.0F; });
    if (!inRange || !std::ranges::is_sorted(stops, {}, &text::Gradient::Stop::offset)) {
        fail(key, "needs offsets from 0 to 1 in increasing order");
    }

    const core::Json* angle = value->contains("angle") ? &value->at("angle") : nullptr;
    if (angle != nullptr && !(angle->is_number() && std::isfinite(angle->get<float>()))) {
        fail(key, "needs an angle in radians");
    }

    out = text::Gradient(stops, angle != nullptr ? angle->get<float>() : text::Gradient::kDown);
}

void PropertyReader::read(std::string_view key, Invalidation what, std::optional<Theme::Color>& out) {
    if (const core::Json* value = take(key, what)) {
        const std::optional<Theme::Color> role = value->is_string() ? Theme::colorFromName(value->get<std::string>()) : std::nullopt;
        if (!role) {
            fail(key, "must name a theme color such as \"accent\" or \"textMuted\"");
        }

        out = role;
    }
}

void PropertyReader::readLength(std::string_view key, Invalidation what, std::optional<float>& out) {
    const core::Json* value = take(key, what);
    if (value == nullptr) {
        return;
    }

    if (value->is_string() && *value == "auto") {
        out.reset();
        return;
    }

    if (!value->is_number() || !(value->get<double>() >= 0.0) || !std::isfinite(value->get<double>())) {
        fail(key, "must be a non-negative number or \"auto\"");
    }

    out = core::JsonNumber::toFloat(*value);
}

void PropertyReader::finish() const {
    for (auto entry = properties.begin(); entry != properties.end(); ++entry) {
        const std::string& key = entry.key();
        if (std::ranges::find(kStructuralKeys, key) == kStructuralKeys.end() && std::ranges::find(*used, key) == used->end()) {
            fail(key, "does not exist");
        }
    }
}

template std::string PropertyReader::describeRange<float>(float minimum, float maximum);
template std::string PropertyReader::describeRange<double>(double minimum, double maximum);
template std::string PropertyReader::describeRange<int>(int minimum, int maximum);

} // namespace haylen::ui
