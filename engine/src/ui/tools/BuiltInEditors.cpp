#include "ui/tools/BuiltInEditors.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

#include <fast_float/fast_float.h>

#include "core/VariantJson.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "ui/tools/UnfinishedValue.hpp"

namespace haylen::ui {

void BuiltInEditors::addTo(PropertyEditors& editors) {
    addKinds(editors);
    addStyles(editors);
}

void BuiltInEditors::addKinds(PropertyEditors& editors) {
    core::Json integer = makeNumberField("value", kIntegerDecimals);
    integer["bind"].update({{"min", "min"}, {"max", "max"}, {"step", "step"}});
    core::Json number = makeNumberField("value", kNumberDecimals);
    number["bind"].update({{"min", "min"}, {"max", "max"}, {"step", "step"}});
    const core::Json slider{{"kind", "haylen.slider"}, {"grow", 1}, {"showValue", false}, {"bind", {{"value", "value"}, {"min", "sliderMin"}, {"max", "sliderMax"}, {"step", "step"}, {"visible", "ranged"}}}};

    editors.add({.type = "boolean", .property = {}}, {.cell = {{"kind", "haylen.toggle"}, {"bind", {{"checked", "value"}}}}, .show = &showBool, .read = &readBool, .accepts = &acceptsBool}, {});
    editors.add({.type = "integer", .property = {}}, {.cell = std::move(integer), .show = &showInteger, .read = &readInteger, .accepts = &acceptsInteger}, {});
    editors.add({.type = "number", .property = {}}, {.cell = makeRow({slider, number}), .show = &showNumber, .read = &readNumber, .accepts = &acceptsNumber}, {});
    editors.add({.type = "string", .property = {}}, {.cell = makeTextField("value", ""), .show = &showString, .read = &readString, .accepts = &acceptsString}, {});
    editors.add({.type = std::string(PropertyEditors::kChoice), .property = {}}, {.cell = {{"kind", "haylen.combo"}, {"grow", 1}, {"bind", {{"items", "choices"}, {"selected", "value"}}}}, .show = &showChoice, .read = &readChoice, .accepts = &acceptsChoice}, {});
    editors.add({.type = "color", .property = {}}, {.cell = {{"kind", "haylen.colorField"}, {"bind", {{"value", "value"}}}}, .show = &showColor, .read = &readColor, .accepts = &acceptsColor}, {});

    for (const Kind kind : {Kind::Vec2, Kind::Vec3, Kind::Dvec3, Kind::Vec4, Kind::Quat}) {
        core::Json fields = core::Json::array();
        for (std::size_t axis = 0; axis < getAxisCount(kind); ++axis) {
            fields.push_back(makeNamed(makeNumberField(kAxes[axis], kNumberDecimals), kAxes[axis]));
        }

        editors.add({.type = std::string(core::EnumNames<core::Variant::Kind>::name(kind)), .property = {}}, {.cell = makeRow(std::move(fields)), .show = &showVector, .read = &readVector, .accepts = &acceptsVector}, {});
    }

    editors.add({.type = std::string(PropertyEditors::kText), .property = {}}, {.cell = makeCheckedField("value", ""), .show = &showText, .read = &readText, .accepts = {}}, {});
}

void BuiltInEditors::addStyles(PropertyEditors& editors) {
    const core::Json swatch{{"kind", "haylen.colorField"}, {"bind", {{"value", "color"}, {"visible", "isColor"}}}};
    editors.add({.type = std::string(PropertyEditors::kPaint), .property = {}}, {.cell = makeRow({swatch, makeCheckedField("text", "Color, role or gradient")}), .show = &showPaint, .read = &readPaint, .accepts = &acceptsPaint}, {});

    core::Json sides = core::Json::array();
    for (const auto& [side, placeholder] : {std::pair{kSides[0], "Top"}, std::pair{kSides[1], "End"}, std::pair{kSides[2], "Bottom"}, std::pair{kSides[3], "Start"}}) {
        sides.push_back(makeCheckedField(side, placeholder));
    }

    editors.add({.type = std::string(PropertyEditors::kEdges), .property = {}}, {.cell = makeRow(std::move(sides)), .show = &showEdges, .read = &readEdges, .accepts = &acceptsEdges}, {});

    core::Json corners = core::Json::array();
    for (const auto& [corner, placeholder] : {std::pair{kCorners[0], "Top start"}, std::pair{kCorners[1], "Top end"}, std::pair{kCorners[2], "Bottom end"}, std::pair{kCorners[3], "Bottom start"}}) {
        corners.push_back(makeCheckedField(corner, placeholder));
    }

    editors.add({.type = std::string(PropertyEditors::kCorners), .property = {}}, {.cell = makeRow(std::move(corners)), .show = &showCorners, .read = &readCorners, .accepts = &acceptsCorners}, {});

    core::Json shadow = core::Json::array();
    for (const std::string_view number : kShadowNumbers) {
        core::Json field = makeNumberField(number, kLengthDecimals);
        if (number == "blur") {
            field["min"] = 0;
        }

        shadow.push_back(makeNamed(std::move(field), number));
    }

    shadow.push_back(makeCheckedField("color", "Color"));
    shadow.push_back({{"kind", "haylen.checkbox"}, {"text", "Inset"}, {"bind", {{"checked", "inset"}}}});
    editors.add({.type = std::string(PropertyEditors::kShadow), .property = {}}, {.cell = makeRow(std::move(shadow)), .show = &showShadow, .read = &readShadow, .accepts = &acceptsShadow}, {});

    core::Json width = makeNumberField("width", kLengthDecimals);
    width["min"] = 0;
    width = makeNamed(std::move(width), "width");
    core::Json styles = core::Json::array();
    for (const std::string_view style : kBorderStyles) {
        styles.push_back({{"id", style}, {"text", style}});
    }

    const core::Json style = makeNamed({{"kind", "haylen.combo"}, {"items", std::move(styles)}, {"bind", {{"selected", "style"}}}}, "style");
    editors.add({.type = std::string(PropertyEditors::kBorder), .property = {}}, {.cell = makeRow({std::move(width), makeCheckedField("color", "Color"), style}), .show = &showBorder, .read = &readBorder, .accepts = &acceptsBorder}, {});
}

core::Json BuiltInEditors::makeNamed(core::Json node, std::string_view field) {
    std::string name(field);
    name.front() = static_cast<char>(name.front() - 'a' + 'A');
    node["accessibilityLabel"] = std::move(name);
    return node;
}

// The fields that no longer show their numbers side by side, such as at a large text scale, wrap onto more lines.
core::Json BuiltInEditors::makeRow(core::Json children) {
    return {{"kind", "haylen.row"}, {"gap", 8}, {"lineGap", 8}, {"wrap", true}, {"grow", 1}, {"children", std::move(children)}};
}

// A number field takes any number unless the fields of its editor bind its range.
core::Json BuiltInEditors::makeNumberField(std::string_view field, int decimals) {
    return {{"kind", "haylen.numberField"}, {"grow", 1}, {"minWidth", 0}, {"decimals", decimals}, {"step", 1}, {"min", std::numeric_limits<double>::lowest()}, {"max", std::numeric_limits<double>::max()}, {"bind", {{"value", field}}}};
}

core::Json BuiltInEditors::makeTextField(std::string_view field, std::string_view placeholder) {
    core::Json node{{"kind", "haylen.textField"}, {"grow", 1}, {"minWidth", 0}, {"bind", {{"value", field}}}};
    if (!placeholder.empty()) {
        node["placeholder"] = placeholder;
    }

    return node;
}

core::Json BuiltInEditors::makeCheckedField(std::string_view field, std::string_view placeholder) {
    core::Json entry = makeTextField(field, placeholder);
    entry.erase("grow");
    const std::string problem = UnfinishedValue::getProblemField(field);
    const core::Json note{{"kind", "haylen.label"}, {"text", ""}, {"visible", false}, {"font", "caption"}, {"color", "dangerText"}, {"bind", {{"text", problem}, {"visible", problem + "Shown"}}}};
    return {{"kind", "haylen.column"}, {"grow", 1}, {"minWidth", 0}, {"gap", 4}, {"alignItems", "stretch"}, {"children", {std::move(entry), note}}};
}

std::size_t BuiltInEditors::getAxisCount(Kind kind) noexcept {
    switch (kind) {
    case Kind::Vec2:
        return 2;
    case Kind::Vec3:
    case Kind::Dvec3:
        return 3;
    default:
        return 4;
    }
}

double BuiltInEditors::requireNumber(const core::Json& value) {
    if (!value.is_number()) {
        throw std::invalid_argument("The editor of a number gave a value that is not a number.");
    }

    return value.get<double>();
}

const std::string& BuiltInEditors::requireText(const core::Json& value) {
    if (!value.is_string()) {
        throw std::invalid_argument("The editor of a text gave a value that is not a string.");
    }

    return value.get_ref<const std::string&>();
}

std::string BuiltInEditors::toText(const core::Variant& value) {
    switch (value.getKind()) {
    case Kind::Integer:
        return std::to_string(value.getInteger());
    case Kind::Number:
        return std::format("{}", value.getNumber());
    case Kind::String:
        return value.getString();
    default:
        return core::VariantJson::toJson(value).dump();
    }
}

core::Variant BuiltInEditors::fromText(std::string_view text) {
    if (text.empty()) {
        return {};
    }

    double number = 0.0;
    const auto [end, error] = fast_float::from_chars(text.data(), text.data() + text.size(), number);
    if (error == std::errc{} && end == text.data() + text.size() && std::isfinite(number)) {
        return core::Variant::fromNumber(number);
    }

    return core::Variant::fromString(std::string(text));
}

core::Variant BuiltInEditors::replaceKey(const core::Variant& map, std::string_view key, const core::Variant& value) {
    std::vector<std::pair<std::string, core::Variant>> entries;
    if (map.getKind() == Kind::Map) {
        const auto keys = map.getKeys();
        const auto values = map.getValues();
        for (std::size_t index = 0; index < keys.size(); ++index) {
            if (keys[index] != key) {
                entries.emplace_back(keys[index], values[index]);
            }
        }
    }

    if (!value.isNil()) {
        entries.emplace_back(std::string(key), value);
    }

    return core::Variant::fromMap(std::move(entries));
}

bool BuiltInEditors::isNumber(const core::Variant& value) noexcept {
    return value.getKind() == Kind::Integer || value.getKind() == Kind::Number;
}

bool BuiltInEditors::isLength(const core::Variant& value) noexcept {
    return isNumber(value) || value.getKind() == Kind::String;
}

bool BuiltInEditors::hasOnlyKeys(const core::Variant& map, std::span<const std::string_view> keys) {
    return std::ranges::all_of(map.getKeys(), [&](const std::string& key) { return std::ranges::find(keys, key) != keys.end(); });
}

bool BuiltInEditors::acceptsBool(const Field&, const core::Variant& value) {
    return value.getKind() == Kind::Boolean;
}

void BuiltInEditors::showBool(const Field&, const core::Variant& value, core::Json& fields) {
    fields["value"] = value.getBool();
}

core::Variant BuiltInEditors::readBool(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    if (!value.is_boolean()) {
        throw std::invalid_argument("The editor of a boolean gave a value that is not a boolean.");
    }

    return core::Variant::fromBool(value.get<bool>());
}

bool BuiltInEditors::acceptsInteger(const Field&, const core::Variant& value) {
    return value.getKind() == Kind::Integer;
}

void BuiltInEditors::showInteger(const Field& field, const core::Variant& value, core::Json& fields) {
    fields["value"] = value.getInteger();
    fields["min"] = field.range ? field.range->min : static_cast<double>(std::numeric_limits<std::int64_t>::lowest());
    fields["max"] = field.range ? field.range->max : static_cast<double>(std::numeric_limits<std::int64_t>::max());
    fields["step"] = field.range && field.range->step > 0.0 ? field.range->step : 1.0;
}

core::Variant BuiltInEditors::readInteger(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    return core::Variant::fromInteger(std::llround(requireNumber(value)));
}

bool BuiltInEditors::acceptsNumber(const Field&, const core::Variant& value) {
    return isNumber(value);
}

// A number with a range shows a slider beside its field, and the slider of a number without one keeps a range that it accepts while it hides.
void BuiltInEditors::showNumber(const Field& field, const core::Variant& value, core::Json& fields) {
    const bool ranged = field.range.has_value();
    fields["value"] = value.getNumber();
    fields["ranged"] = ranged;
    fields["min"] = ranged ? field.range->min : std::numeric_limits<double>::lowest();
    fields["max"] = ranged ? field.range->max : std::numeric_limits<double>::max();
    fields["sliderMin"] = ranged ? field.range->min : 0.0;
    fields["sliderMax"] = ranged ? field.range->max : 1.0;
    fields["step"] = ranged ? field.range->step : 1.0;
}

core::Variant BuiltInEditors::readNumber(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    return core::Variant::fromNumber(requireNumber(value));
}

bool BuiltInEditors::acceptsString(const Field&, const core::Variant& value) {
    return value.getKind() == Kind::String;
}

void BuiltInEditors::showString(const Field&, const core::Variant& value, core::Json& fields) {
    fields["value"] = value.getString();
}

core::Variant BuiltInEditors::readString(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    return core::Variant::fromString(requireText(value));
}

bool BuiltInEditors::acceptsChoice(const Field&, const core::Variant& value) {
    return value.getKind() == Kind::Integer || value.getKind() == Kind::String;
}

// An enum of the type registry holds the number of its value, which the combo shows by its name.
void BuiltInEditors::showChoice(const Field& field, const core::Variant& value, core::Json& fields) {
    core::Json choices = core::Json::array();
    for (const std::string& choice : field.choices) {
        choices.push_back({{"id", choice}, {"text", choice}});
    }

    fields["choices"] = std::move(choices);
    if (value.getKind() == Kind::String) {
        fields["value"] = value.getString();
        return;
    }

    const std::string_view name = field.property != nullptr ? field.property->getEnumName(value.getInteger()) : std::string_view();
    fields["value"] = name.empty() ? std::to_string(value.getInteger()) : std::string(name);
}

core::Variant BuiltInEditors::readChoice(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    return core::Variant::fromString(requireText(value));
}

bool BuiltInEditors::acceptsColor(const Field&, const core::Variant& value) {
    return value.getKind() == Kind::Color;
}

void BuiltInEditors::showColor(const Field&, const core::Variant& value, core::Json& fields) {
    fields["value"] = value.getColor().toHex();
}

core::Variant BuiltInEditors::readColor(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    const std::optional<math::Color> color = math::Color::parse(requireText(value));
    if (!color) {
        throw std::invalid_argument("The editor of a color gave a value that is not a color.");
    }

    return core::Variant::fromColor(*color);
}

bool BuiltInEditors::acceptsVector(const Field& field, const core::Variant& value) {
    return core::EnumNames<core::Variant::Kind>::name(value.getKind()) == field.type;
}

void BuiltInEditors::showVector(const Field&, const core::Variant& value, core::Json& fields) {
    const core::Json components = core::VariantJson::toJson(value);
    for (std::size_t axis = 0; axis < components.size(); ++axis) {
        fields[kAxes[axis]] = components[axis];
    }
}

core::Variant BuiltInEditors::readVector(const Field&, const core::Variant& current, std::string_view changed, const core::Json& value) {
    const auto axis = std::ranges::find(kAxes, changed);
    const auto index = static_cast<std::size_t>(axis - kAxes.begin());
    if (axis == kAxes.end() || index >= getAxisCount(current.getKind())) {
        throw std::invalid_argument("The editor of a vector changed a field that the vector does not have.");
    }

    const double wide = requireNumber(value);
    const auto number = static_cast<float>(wide);
    switch (current.getKind()) {
    case Kind::Vec2: {
        math::Vec2 vector = current.getVec2();
        (index == 0 ? vector.x : vector.y) = number;
        return core::Variant::fromVec2(vector);
    }
    case Kind::Vec3: {
        math::Vec3 vector = current.getVec3();
        std::array<float*, 3> components{&vector.x, &vector.y, &vector.z};
        *components[index] = number;
        return core::Variant::fromVec3(vector);
    }
    case Kind::Dvec3: {
        math::DVec3 vector = current.getDVec3();
        std::array<double*, 3> components{&vector.x, &vector.y, &vector.z};
        *components[index] = wide;
        return core::Variant::fromDVec3(vector);
    }
    case Kind::Vec4: {
        math::Vec4 vector = current.getVec4();
        std::array<float*, 4> components{&vector.x, &vector.y, &vector.z, &vector.w};
        *components[index] = number;
        return core::Variant::fromVec4(vector);
    }
    default: {
        math::Quat rotation = current.getQuat();
        std::array<float*, 4> components{&rotation.x, &rotation.y, &rotation.z, &rotation.w};
        *components[index] = number;
        return core::Variant::fromQuat(rotation);
    }
    }
}

bool BuiltInEditors::acceptsPaint(const Field&, const core::Variant& value) {
    return value.getKind() == Kind::String || value.getKind() == Kind::Map || value.getKind() == Kind::List;
}

// A paint shows in text as a style writes it, with the swatch of its color when it is a color of its own.
void BuiltInEditors::showPaint(const Field&, const core::Variant& value, core::Json& fields) {
    const std::optional<math::Color> color = value.getKind() == Kind::String ? math::Color::parse(value.getString()) : std::nullopt;
    fields["text"] = toText(value);
    fields["isColor"] = color.has_value();
    fields["color"] = color.value_or(math::Color::white()).toHex();
}

core::Variant BuiltInEditors::readPaint(const Field&, const core::Variant&, std::string_view changed, const core::Json& value) {
    const std::string& text = requireText(value);
    if (changed == "text" && (text.starts_with('{') || text.starts_with('['))) {
        return readText({}, {}, changed, value);
    }

    return core::Variant::fromString(text);
}

bool BuiltInEditors::acceptsEdges(const Field&, const core::Variant& value) {
    if (isLength(value)) {
        return true;
    }

    if (value.getKind() == Kind::List) {
        const auto sides = value.getList();
        return (sides.size() == 2 || sides.size() == 4) && std::ranges::all_of(sides, &isLength);
    }

    return value.getKind() == Kind::Map && hasOnlyKeys(value, kEdgeKeys) && std::ranges::all_of(value.getValues(), &isLength);
}

// Each side takes its own value, or the value of its axis, or zero, as a style reads it.
void BuiltInEditors::showEdges(const Field&, const core::Variant& value, core::Json& fields) {
    if (value.getKind() == Kind::List) {
        const auto sides = value.getList();
        for (std::size_t side = 0; side < kSides.size(); ++side) {
            fields[kSides[side]] = toText(sides.size() == 2 ? sides[side % 2] : sides[side]);
        }

        return;
    }

    if (value.getKind() != Kind::Map) {
        for (const std::string_view side : kSides) {
            fields[side] = toText(value);
        }

        return;
    }

    const bool physical = value.find("left") != nullptr || value.find("right") != nullptr;
    for (std::size_t side = 0; side < kSides.size(); ++side) {
        const std::string_view axis = side % 2 == 0 ? "vertical" : "horizontal";
        const core::Variant* own = value.find(physical ? kPhysicalSides[side] : kSides[side]);
        const core::Variant* found = own != nullptr ? own : value.find(axis);
        fields[kSides[side]] = found != nullptr ? toText(*found) : std::string("0");
    }
}

// A change of one side writes every side, by their physical names when the value named them so.
core::Variant BuiltInEditors::readEdges(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value) {
    core::Json shown = core::Json::object();
    showEdges(field, current, shown);
    shown[changed] = requireText(value);

    const bool physical = current.getKind() == Kind::Map && (current.find("left") != nullptr || current.find("right") != nullptr);
    std::vector<std::pair<std::string, core::Variant>> entries;
    for (std::size_t side = 0; side < kSides.size(); ++side) {
        const core::Variant length = fromText(shown[kSides[side]].get_ref<const std::string&>());
        entries.emplace_back(physical ? kPhysicalSides[side] : kSides[side], length.isNil() ? core::Variant::fromInteger(0) : length);
    }

    return core::Variant::fromMap(std::move(entries));
}

bool BuiltInEditors::acceptsCorners(const Field&, const core::Variant& value) {
    if (isLength(value)) {
        return true;
    }

    return value.getKind() == Kind::Map && hasOnlyKeys(value, kCorners) && std::ranges::all_of(value.getValues(), &isCorner);
}

// A corner is a radius, or a table of the horizontal and the vertical radius of an ellipse.
bool BuiltInEditors::isCorner(const core::Variant& corner) {
    if (isLength(corner)) {
        return true;
    }

    return corner.getKind() == Kind::Map && corner.getKeys().size() == 2 && corner.find("x") != nullptr && corner.find("y") != nullptr && isLength(*corner.find("x")) && isLength(*corner.find("y"));
}

void BuiltInEditors::showCorners(const Field&, const core::Variant& value, core::Json& fields) {
    for (const std::string_view corner : kCorners) {
        if (value.getKind() != Kind::Map) {
            fields[corner] = toCornerText(value);
            continue;
        }

        const core::Variant* found = value.find(corner);
        fields[corner] = found != nullptr ? toCornerText(*found) : std::string("0");
    }
}

core::Variant BuiltInEditors::readCorners(const Field& field, const core::Variant& current, std::string_view changed, const core::Json& value) {
    core::Json shown = core::Json::object();
    showCorners(field, current, shown);
    shown[changed] = requireText(value);

    std::vector<std::pair<std::string, core::Variant>> entries;
    for (const std::string_view corner : kCorners) {
        const core::Variant radius = fromCornerText(shown[corner].get_ref<const std::string&>());
        entries.emplace_back(corner, radius.isNil() ? core::Variant::fromInteger(0) : radius);
    }

    return core::Variant::fromMap(std::move(entries));
}

// A corner that rounds by two radii shows them apart, such as `8 16`.
std::string BuiltInEditors::toCornerText(const core::Variant& corner) {
    if (corner.getKind() != Kind::Map) {
        return toText(corner);
    }

    return toText(*corner.find("x")) + " " + toText(*corner.find("y"));
}

core::Variant BuiltInEditors::fromCornerText(std::string_view text) {
    const std::size_t space = text.find(' ');
    if (space == std::string_view::npos) {
        return fromText(text);
    }

    return core::Variant::fromMap({{"x", fromText(text.substr(0, space))}, {"y", fromText(text.substr(space + 1))}});
}

bool BuiltInEditors::acceptsShadow(const Field&, const core::Variant& value) {
    if (value.getKind() != Kind::Map || !hasOnlyKeys(value, kShadowKeys)) {
        return false;
    }

    const core::Variant* inset = value.find("inset");
    const core::Variant* color = value.find("color");
    const bool numbers = std::ranges::all_of(kShadowNumbers, [&](std::string_view key) { return value.find(key) == nullptr || isNumber(*value.find(key)); });
    return numbers && (inset == nullptr || inset->getKind() == Kind::Boolean) && (color == nullptr || color->getKind() == Kind::String);
}

void BuiltInEditors::showShadow(const Field&, const core::Variant& value, core::Json& fields) {
    for (const std::string_view number : kShadowNumbers) {
        const core::Variant* found = value.find(number);
        fields[number] = found != nullptr ? found->getNumber() : 0.0;
    }

    const core::Variant* color = value.find("color");
    const core::Variant* inset = value.find("inset");
    fields["color"] = color != nullptr ? toText(*color) : std::string();
    fields["inset"] = inset != nullptr && inset->getBool();
}

core::Variant BuiltInEditors::readShadow(const Field&, const core::Variant& current, std::string_view changed, const core::Json& value) {
    if (changed == "color") {
        return replaceKey(current, changed, fromText(requireText(value)));
    }

    if (changed == "inset") {
        return replaceKey(current, changed, readBool({}, {}, changed, value));
    }

    return replaceKey(current, changed, core::Variant::fromNumber(requireNumber(value)));
}

bool BuiltInEditors::acceptsBorder(const Field&, const core::Variant& value) {
    if (isNumber(value)) {
        return true;
    }

    if (value.getKind() != Kind::Map || !hasOnlyKeys(value, kBorderKeys)) {
        return false;
    }

    const core::Variant* width = value.find("width");
    const core::Variant* style = value.find("style");
    const bool knownStyle = style != nullptr && style->getKind() == Kind::String && std::ranges::find(kBorderStyles, style->getString()) != kBorderStyles.end();
    return (width == nullptr || isNumber(*width)) && (style == nullptr || knownStyle);
}

void BuiltInEditors::showBorder(const Field&, const core::Variant& value, core::Json& fields) {
    if (value.getKind() != Kind::Map) {
        fields["width"] = value.getNumber();
        fields["color"] = std::string();
        fields["style"] = kBorderStyles[0];
        return;
    }

    const core::Variant* width = value.find("width");
    const core::Variant* color = value.find("color");
    const core::Variant* style = value.find("style");
    fields["width"] = width != nullptr ? width->getNumber() : 0.0;
    fields["color"] = color != nullptr ? toText(*color) : std::string();
    fields["style"] = style != nullptr ? style->getString() : std::string(kBorderStyles[0]);
}

// A change of a border that is one width keeps that width in a table with the change.
core::Variant BuiltInEditors::readBorder(const Field&, const core::Variant& current, std::string_view changed, const core::Json& value) {
    const core::Variant table = current.getKind() == Kind::Map ? current : core::Variant::fromMap({{"width", current}});
    if (changed == "width") {
        return replaceKey(table, changed, core::Variant::fromNumber(requireNumber(value)));
    }

    if (changed == "color") {
        return replaceKey(table, changed, fromText(requireText(value)));
    }

    return replaceKey(table, changed, core::Variant::fromString(requireText(value)));
}

// An object of the app has no text, so its editor shows the name of its kind, which the tool keeps from being changed.
void BuiltInEditors::showText(const Field&, const core::Variant& value, core::Json& fields) {
    fields["value"] = value.getKind() == Kind::Object ? std::string("object") : core::VariantJson::toJson(value).dump();
}

core::Variant BuiltInEditors::readText(const Field&, const core::Variant&, std::string_view, const core::Json& value) {
    const core::Json parsed = core::Json::parse(requireText(value), nullptr, false);
    if (parsed.is_discarded()) {
        throw UnfinishedValue("Write a value in JSON, such as 12, \"text\", [1, 2] or {\"x\": 1}.");
    }

    return core::VariantJson::fromJson(parsed);
}

} // namespace haylen::ui
