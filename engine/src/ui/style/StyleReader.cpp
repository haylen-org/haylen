#include "ui/style/StyleReader.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include <fast_float/fast_float.h>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::ui {

void StyleReader::read(const core::Json& value, std::string_view path, ComponentStyle& style) {
    if (!value.is_object()) {
        throw std::invalid_argument(PropertyReader::describeProperty(path) + " must be a table of style values, parts and blocks of states and conditions.");
    }

    core::Json roles = core::Json::object();
    for (const auto& [key, section] : value.items()) {
        if (isRoleKey(key)) {
            roles[key] = section;
        }
    }

    if (!roles.empty()) {
        style.setRoles(std::make_shared<const Style>(Style::fromJson(roles, path)));
    }

    readPart(value, std::string(path), style.getNode(), &style);
}

// A key is a value, a block of states and conditions, the values of an edge of the life of the node or, at the top of the style, a section of theme roles or a part, whose table holds values and blocks of its own.
void StyleReader::readPart(const core::Json& table, const std::string& path, PartStyle& part, ComponentStyle* style) {
    std::vector<std::string_view> used;
    PropertyReader reader(table, path, used);
    readValues(reader, part.getBase());

    for (const auto& [key, value] : table.items()) {
        if (isValueKey(key) || (style != nullptr && isRoleKey(key))) {
            continue;
        }

        if (const std::optional<PartStyle::Edge> edge = core::EnumNames<PartStyle::Edge>::fromName(key)) {
            readEdge(value, path + "." + key, *edge, part);
            continue;
        }

        if (const std::optional<StyleKey> blockKey = StyleKey::parse(key)) {
            if (!value.is_object()) {
                reader.fail(key, "must be a table of the values of that case");
            }

            const std::string blockPath = path + "." + key;
            std::vector<std::string_view> blockUsed;
            PropertyReader block(value, blockPath, blockUsed);
            readValues(block, part.getBlock(*blockKey));
            for (const auto& [inner, ignored] : value.items()) {
                if (!isValueKey(inner)) {
                    block.fail(inner, "is not a style value. A block holds values only and joins states and conditions with a dot, such as \"selected.hovered\"");
                }
            }

            continue;
        }

        if (style == nullptr) {
            reader.fail(key, "is not a style value, a state or a condition");
        }

        if (!value.is_object()) {
            reader.fail(key, "must be a table, since a key that is not a style value, a state or a condition names a part");
        }

        readPart(value, path + "." + key, style->getPart(key), nullptr);
    }
}

void StyleReader::readValues(PropertyReader& reader, StyleBlock& block) {
    readBox(reader, block.box);
    readText(reader, block.text);
    readEffects(reader, block.effects);
    readMotion(reader, block.motion);
    readProperties(reader, block.properties);
}

// The values of an edge are values only, without blocks or transitions, since the node moves between them and its style with the transitions of its style.
void StyleReader::readEdge(const core::Json& value, const std::string& path, PartStyle::Edge edge, PartStyle& part) {
    if (!value.is_object()) {
        throw std::invalid_argument(PropertyReader::describeProperty(path) + " must be a table of the style values the node moves from as it appears or to as it disappears.");
    }

    std::vector<std::string_view> used;
    PropertyReader reader(value, path, used);
    StyleBlock values;
    readValues(reader, values);
    for (const auto& [inner, ignored] : value.items()) {
        if (!isValueKey(inner) || inner == "transition" || inner == "transitions") {
            reader.fail(inner, "is not a style value that a node appears from or disappears to");
        }
    }

    part.setEdge(edge, std::move(values));
}

void StyleReader::readBox(PropertyReader& reader, BoxStyle& box) {
    const Invalidation none;
    if (const core::Json* value = reader.take("background", none)) {
        box.background = readPaints(reader, "background", *value);
    }

    if (const core::Json* value = reader.take("border", none)) {
        readBorder(reader, "border", *value, box.border);
    }

    reader.readChoice<graphics2d::Box2D::BorderAlign>("borderAlign", none, box.borderAlign);

    if (const core::Json* value = reader.take("radius", none)) {
        box.radius = readCorners(reader, "radius", *value, slots(box, BoxStyle::Slot::RadiusTopStart));
    }

    readCornerShape(reader, box);

    if (const core::Json* value = reader.take("polygon", none)) {
        box.polygon = readPolygon(reader, *value);
    }

    if (const core::Json* value = reader.take("shadows", none)) {
        box.shadows = readShadows(reader, "shadows", *value);
    }

    if (const core::Json* value = reader.take("elevation", none)) {
        box.elevation = readElevation(reader, *value);
    }

    if (const core::Json* value = reader.take("outline", none)) {
        box.outline = readOutline(reader, "outline", *value);
    }

    if (const core::Json* value = reader.take("padding", none)) {
        box.padding = readEdges(reader, "padding", *value, false, slots(box, BoxStyle::Slot::PaddingTop));
    }

    if (const core::Json* value = reader.take("margin", none)) {
        box.margin = readEdges(reader, "margin", *value, true, slots(box, BoxStyle::Slot::MarginTop));
    }

    const std::array<std::tuple<std::string_view, std::optional<float>*, BoxStyle::Slot>, 6> sizes{{{"width", &box.width, BoxStyle::Slot::Width}, {"height", &box.height, BoxStyle::Slot::Height}, {"minWidth", &box.minWidth, BoxStyle::Slot::MinWidth}, {"maxWidth", &box.maxWidth, BoxStyle::Slot::MaxWidth}, {"minHeight", &box.minHeight, BoxStyle::Slot::MinHeight}, {"maxHeight", &box.maxHeight, BoxStyle::Slot::MaxHeight}}};
    for (const auto& [key, size, slot] : sizes) {
        if (const core::Json* value = reader.take(key, none)) {
            *size = readLength(reader, key, *value, "must be a non-negative number or a space of the theme such as \"space.medium\"", 0.0F, box.tokens[static_cast<std::size_t>(slot)]);
        }
    }
}

std::span<std::optional<Theme::Length>, 4> StyleReader::slots(BoxStyle& box, BoxStyle::Slot first) noexcept {
    return std::span<std::optional<Theme::Length>, 4>(box.tokens.data() + static_cast<std::size_t>(first), 4);
}

// An elevation is a level from 0 to 5 or the name of a level of the theme, such as `elevation.2`.
float StyleReader::readElevation(const PropertyReader& reader, const core::Json& value) {
    constexpr std::string_view kProblem = "must be a level from 0 to 5 or a level of the theme such as \"elevation.2\"";
    if (value.is_string()) {
        const std::string& text = value.get_ref<const std::string&>();
        int level = -1;
        const std::string_view digits = std::string_view(text).substr(std::min(text.size(), Theme::kElevationPrefix.size()));
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), level);
        if (!text.starts_with(Theme::kElevationPrefix) || error != std::errc{} || end != digits.data() + digits.size() || level < 0 || level > static_cast<int>(BoxStyle::kMaxElevation)) {
            reader.fail("elevation", kProblem);
        }

        return static_cast<float>(level);
    }

    const float level = readNumber(reader, "elevation", value, kProblem, 0.0F);
    if (level > BoxStyle::kMaxElevation) {
        reader.fail("elevation", kProblem);
    }

    return level;
}

// A length is a number or a token of the theme that the token names, which the resolver reads from the theme each time the style resolves.
float StyleReader::readLength(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string_view problem, float minimum, std::optional<Theme::Length>& token) {
    token.reset();
    if (!value.is_string()) {
        return readNumber(reader, key, value, problem, minimum);
    }

    token = Theme::LengthTokens::fromName(value.get_ref<const std::string&>());
    if (!token) {
        reader.fail(key, problem);
    }

    return 0.0F;
}

void StyleReader::readText(PropertyReader& reader, TextStyle& text) {
    const Invalidation none;
    if (const core::Json* value = reader.take("color", none)) {
        text.color = requireColor(reader, "color", *value);
    }

    if (const core::Json* value = reader.take("font", none)) {
        if (!value->is_string() || value->get_ref<const std::string&>().empty()) {
            reader.fail("font", "must name a theme font role such as \"title\" or a font family that the UI registered");
        }

        text.font = value->get<std::string>();
    }

    reader.read("size", none, text.size, 1.0F);

    for (const auto& [key, field] : {std::pair{std::string_view("bold"), &text.bold}, std::pair{std::string_view("italic"), &text.italic}}) {
        if (reader.has(key)) {
            bool flag = false;
            reader.read(key, none, flag);
            *field = flag;
        }
    }
}

void StyleReader::readProperties(PropertyReader& reader, std::vector<StyleBlock::PropertyValue>& properties) {
    const core::Json* table = reader.take("properties", {});
    if (table == nullptr) {
        return;
    }

    if (!table->is_object()) {
        reader.fail("properties", "must be a table that maps the name of each style property of the kind to a color or a number");
    }

    for (const auto& [name, value] : table->items()) {
        const std::string key = "properties." + name;
        if (value.is_number()) {
            properties.emplace_back(name, readNumber(reader, key, value, "must be a color or a finite number", std::numeric_limits<float>::lowest()));
        } else if (const std::optional<Style::Color> color = parseColor(value)) {
            properties.emplace_back(name, *color);
        } else {
            reader.fail(key, "must be a color or a finite number");
        }
    }
}

void StyleReader::readEffects(PropertyReader& reader, Effects& effects) {
    const Invalidation none;
    reader.read("opacity", none, effects.opacity, 0.0F, 1.0F);
    if (const core::Json* value = reader.take("tint", none)) {
        effects.tint = requireColor(reader, "tint", *value);
    }

    if (const core::Json* value = reader.take("transform", none)) {
        readTransform(reader, *value, effects);
    }

    if (const core::Json* value = reader.take("filter", none)) {
        effects.filter = readFilter(reader, "filter", *value);
    }

    if (const core::Json* value = reader.take("backdrop", none)) {
        effects.backdrop = readBackdrop(reader, *value);
    }

    if (const core::Json* value = reader.take("blendMode", none)) {
        const std::optional<graphics::BlendMode::Type> mode = value->is_string() ? core::EnumNames<graphics::BlendMode::Type>::fromName(value->get_ref<const std::string&>()) : std::nullopt;
        if (!mode) {
            reader.fail("blendMode", "must be a blend mode such as \"alpha\", \"multiply\", \"screen\" or \"overlay\"");
        }

        effects.blendMode = *mode;
    }

    if (const core::Json* value = reader.take("mask", none)) {
        effects.mask = readMask(reader, *value);
    }

    reader.readChoice<Effects::Clip>("clip", none, effects.clip);
}

// A filter is a list of functions, each a table with one key that names it, such as `{{blur = 4}, {saturate = 0.5}}`, with one drop shadow at most, as the renderer folds them.
std::vector<Effects::FilterFunction> StyleReader::readFilter(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    if (!PropertyReader::isList(value)) {
        reader.fail(key, "must be a list of filter functions, such as {{blur = 4}, {saturate = 0.5}}");
    }

    std::vector<Effects::FilterFunction> functions;
    for (const core::Json& entry : value) {
        functions.push_back(readFilterFunction(reader, key, entry));
    }

    const auto shadows = std::ranges::count_if(functions, [](const Effects::FilterFunction& entry) { return entry.function.kind == graphics2d::Filter2D::Kind::DropShadow; });
    if (shadows > 1) {
        reader.fail(key, "takes one drop shadow, so a node that needs another one wraps its content in a node with a filter of its own");
    }

    if (std::ranges::count_if(functions, [](const Effects::FilterFunction& entry) { return entry.function.map.has_value(); }) > 1) {
        reader.fail(key, "takes one blur that changes over the node, so a node that needs another one wraps its content in a node with a filter of its own");
    }

    return functions;
}

Effects::FilterFunction StyleReader::readFilterFunction(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    constexpr std::string_view kProblem = "must hold filter functions, each a table with one key that names it: \"blur\", \"brightness\", \"contrast\", \"saturate\", \"grayscale\", \"hueRotate\", \"invert\", \"sepia\", \"dropShadow\" or \"colorMatrix\"";
    if (!value.is_object() || value.size() != 1) {
        reader.fail(key, kProblem);
    }

    const std::string name = value.begin().key();
    const core::Json& argument = value.begin().value();
    const std::optional<graphics2d::Filter2D::Kind> kind = core::EnumNames<graphics2d::Filter2D::Kind>::fromName(name);
    if (!kind) {
        reader.fail(key, kProblem);
    }

    Effects::FilterFunction function{.function = {.kind = *kind}};
    if (*kind == graphics2d::Filter2D::Kind::DropShadow) {
        constexpr std::string_view kShadowProblem = "must give a drop shadow as a table with \"x\", \"y\", \"blur\" and \"color\"";
        if (!argument.is_object()) {
            reader.fail(key, kShadowProblem);
        }

        requireKeys(reader, key, argument, {"x", "y", "blur", "color"});
        graphics2d::Filter2D::DropShadow& shadow = function.function.shadow;
        for (const auto& [field, target, minimum] : {std::tuple{"x", &shadow.offset.x, -1.0e9F}, std::tuple{"y", &shadow.offset.y, -1.0e9F}, std::tuple{"blur", &shadow.blur, 0.0F}}) {
            if (argument.contains(field)) {
                *target = readNumber(reader, key, argument.at(field), kShadowProblem, minimum);
            }
        }

        function.shadowColor = argument.contains("color") ? requireColor(reader, key, argument.at("color")) : Style::Color(math::Color{0.0F, 0.0F, 0.0F, 0.4F});
        return function;
    }

    if (*kind == graphics2d::Filter2D::Kind::ColorMatrix) {
        constexpr std::string_view kMatrixProblem = "must give a color matrix as a list of 20 numbers, four rows of five";
        if (!PropertyReader::isList(argument) || argument.size() != function.function.matrix.values.size()) {
            reader.fail(key, kMatrixProblem);
        }

        for (std::size_t index = 0; index < function.function.matrix.values.size(); ++index) {
            function.function.matrix.values[index] = readNumber(reader, key, argument.at(index), kMatrixProblem, -1.0e9F);
        }

        return function;
    }

    if (*kind == graphics2d::Filter2D::Kind::Blur && argument.is_object()) {
        function.function.map = readBlurMap(reader, key, argument, function.blurImage);
        return function;
    }

    const bool turns = *kind == graphics2d::Filter2D::Kind::HueRotate;
    const bool share = *kind == graphics2d::Filter2D::Kind::Grayscale || *kind == graphics2d::Filter2D::Kind::Invert || *kind == graphics2d::Filter2D::Kind::Sepia;
    const std::string problem = std::format("must give \"{}\" {}", name, turns ? "an angle in radians" : (share ? "an amount from 0 to 1" : "an amount of zero or more"));
    function.function.amount = readNumber(reader, key, argument, problem, turns ? -1.0e9F : 0.0F);
    if (share && function.function.amount > 1.0F) {
        reader.fail(key, problem);
    }

    return function;
}

// The map of a blur names its kind, its points as shares of the box of the node and its stops, each an offset with the radius there in UI units, and the kind `map` a picture of the package.
graphics2d::BlurMap2D StyleReader::readBlurMap(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string& image) {
    using Map = graphics2d::BlurMap2D;
    requireKeys(reader, key, value, {"kind", "edge", "from", "to", "center", "reach", "stops", "image"});
    Map map;
    if (value.contains("kind")) {
        const core::Json& kind = value.at("kind");
        const std::optional<Map::Kind> found = kind.is_string() ? core::EnumNames<Map::Kind>::fromName(kind.get_ref<const std::string&>()) : std::nullopt;
        if (!found) {
            reader.fail(key, "must name the kind of its blur \"linear\", \"radial\" or \"map\"");
        }

        map.kind = *found;
    }

    if (value.contains("edge")) {
        const core::Json& edge = value.at("edge");
        const std::optional<Map::Edge> found = edge.is_string() ? core::EnumNames<Map::Edge>::fromName(edge.get_ref<const std::string&>()) : std::nullopt;
        if (!found) {
            reader.fail(key, "must name the edge of its blur \"unbounded\" or \"bounded\"");
        }

        map.edge = *found;
    }

    for (const auto& [field, target] : {std::pair{"from", &map.from}, std::pair{"to", &map.to}, std::pair{"center", &map.center}}) {
        if (value.contains(field)) {
            *target = readPair(reader, key, value.at(field), "must give the points of its blur as {x, y} shares of the box");
        }
    }

    if (value.contains("reach")) {
        const core::Json& reach = value.at("reach");
        map.reach = reach.is_number() ? math::Vec2{core::JsonNumber::toFloat(reach), core::JsonNumber::toFloat(reach)} : readPair(reader, key, reach, "must give the reach of its blur as a share of the box or {x, y} shares");
    }

    const bool pictured = value.contains("image") && value.at("image").is_string() && !value.at("image").get_ref<const std::string&>().empty();
    if (pictured != (map.kind == Map::Kind::Map)) {
        reader.fail(key, "must name a picture in \"image\" for a blur of the kind \"map\" alone");
    }

    if (pictured) {
        image = value.at("image").get<std::string>();
    }

    map.setStops(readBlurStops(reader, key, value));
    if (map.kind == Map::Kind::Linear && map.from == map.to) {
        reader.fail(key, "must give two different points in \"from\" and \"to\" of its blur");
    }

    if (!(map.reach.x > 0.0F && map.reach.y > 0.0F)) {
        reader.fail(key, "must give the reach of its blur above 0");
    }

    return map;
}

std::vector<graphics2d::BlurMap2D::Stop> StyleReader::readBlurStops(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    const std::string problem = std::format("must list from 1 to {} stops of its blur, each an offset from 0 to 1 in order with its radius, such as {{{{0, 24}}, {{1, 0}}}}", graphics2d::BlurMap2D::kMaxStops);
    const auto list = value.find("stops");
    if (list == value.end() || !PropertyReader::isList(*list) || list->empty() || list->size() > graphics2d::BlurMap2D::kMaxStops) {
        reader.fail(key, problem);
    }

    std::vector<graphics2d::BlurMap2D::Stop> stops;
    float previous = 0.0F;
    for (const core::Json& entry : *list) {
        if (!PropertyReader::isList(entry) || entry.size() != 2) {
            reader.fail(key, problem);
        }

        const graphics2d::BlurMap2D::Stop stop{.offset = readNumber(reader, key, entry[0], problem, previous), .radius = readNumber(reader, key, entry[1], problem, 0.0F)};
        if (stop.offset > 1.0F) {
            reader.fail(key, problem);
        }

        previous = stop.offset;
        stops.push_back(stop);
    }

    return stops;
}

// A backdrop is `"glass"`, a table of the values of the glass, or a list of filter functions.
Effects::Backdrop StyleReader::readBackdrop(const PropertyReader& reader, const core::Json& value) {
    constexpr std::string_view kProblem = "must be \"glass\", a table of glass with \"blur\", \"saturation\", \"brightness\", \"tint\", \"rim\", \"rimWidth\" and \"refraction\", or a list of filter functions";
    Effects::Backdrop backdrop;
    if (value.is_string() && value.get_ref<const std::string&>() == kGlass) {
        backdrop.glass.emplace();
        return backdrop;
    }

    if (PropertyReader::isList(value)) {
        backdrop.filter = readFilter(reader, "backdrop", value);
        if (std::ranges::any_of(backdrop.filter, [](const Effects::FilterFunction& entry) { return entry.function.kind == graphics2d::Filter2D::Kind::DropShadow; })) {
            reader.fail("backdrop", "takes no drop shadow, since it shows what lies behind the node");
        }

        return backdrop;
    }

    if (!value.is_object()) {
        reader.fail("backdrop", kProblem);
    }

    requireKeys(reader, "backdrop", value, {"blur", "saturation", "brightness", "tint", "rim", "rimWidth", "refraction"});
    graphics2d::Glass2D& glass = backdrop.glass.emplace();
    const bool mapped = value.contains("blur") && value.at("blur").is_object();
    if (mapped) {
        glass.blurMap = readBlurMap(reader, "backdrop", value.at("blur"), backdrop.blurImage);
        glass.blur = 0.0F;
    } else if (value.contains("blur")) {
        glass.blur = readNumber(reader, "backdrop", value.at("blur"), kProblem, 0.0F);
    }

    for (const auto& [field, target] : {std::pair{"saturation", &glass.saturation}, std::pair{"brightness", &glass.brightness}, std::pair{"rim", &glass.rim}, std::pair{"rimWidth", &glass.rimWidth}, std::pair{"refraction", &glass.refraction}}) {
        if (value.contains(field)) {
            *target = readNumber(reader, "backdrop", value.at(field), kProblem, 0.0F);
        }
    }

    if (glass.rim > 1.0F) {
        reader.fail("backdrop", "takes a rim from 0 to 1");
    }

    if (value.contains("tint")) {
        backdrop.tint = requireColor(reader, "backdrop", value.at("tint"));
    }

    return backdrop;
}

// A mask is a gradient, as a background takes it, or `{image = "path"}`, each with an optional `mode`.
Effects::Mask StyleReader::readMask(const PropertyReader& reader, const core::Json& value) {
    constexpr std::string_view kProblem = "must be a gradient such as {gradient = \"linear\", stops = {...}} or a picture such as {image = \"images/fade.png\"}, each with an optional \"mode\" of \"inside\" or \"outside\"";
    if (!value.is_object()) {
        reader.fail("mask", kProblem);
    }

    Effects::Mask mask;
    core::Json shape = value;
    if (shape.contains("mode")) {
        const core::Json& mode = shape.at("mode");
        const std::optional<graphics2d::Renderer2D::MaskMode> found = mode.is_string() ? core::EnumNames<graphics2d::Renderer2D::MaskMode>::fromName(mode.get_ref<const std::string&>()) : std::nullopt;
        if (!found) {
            reader.fail("mask", kProblem);
        }

        mask.mode = *found;
        shape.erase("mode");
    }

    if (shape.contains("image")) {
        requireKeys(reader, "mask", shape, {"image"});
        if (!shape.at("image").is_string() || shape.at("image").get_ref<const std::string&>().empty()) {
            reader.fail("mask", kProblem);
        }

        mask.image = shape.at("image").get<std::string>();
        return mask;
    }

    if (!shape.contains("gradient")) {
        reader.fail("mask", kProblem);
    }

    mask.gradient = readGradient(reader, "mask", shape);
    return mask;
}

// A transform moves the node by `translateX` and `translateY` and scales it around its center by `scale`, or by `scaleX` and `scaleY` apart.
void StyleReader::readTransform(const PropertyReader& reader, const core::Json& value, Effects& effects) {
    constexpr std::string_view kProblem = "must be a table with \"translateX\", \"translateY\" and \"scale\", or \"scaleX\" and \"scaleY\"";
    if (!value.is_object()) {
        reader.fail("transform", kProblem);
    }

    requireKeys(reader, "transform", value, {"translateX", "translateY", "scale", "scaleX", "scaleY"});
    if (value.contains("scale") && (value.contains("scaleX") || value.contains("scaleY"))) {
        reader.fail("transform", "takes either \"scale\" or \"scaleX\" and \"scaleY\"");
    }

    const float scale = readTransformNumber(reader, value, "scale", 1.0F);
    effects.translate = math::Vec2{readTransformNumber(reader, value, "translateX", 0.0F), readTransformNumber(reader, value, "translateY", 0.0F)};
    effects.scale = math::Vec2{readTransformNumber(reader, value, "scaleX", scale), readTransformNumber(reader, value, "scaleY", scale)};
}

float StyleReader::readTransformNumber(const PropertyReader& reader, const core::Json& value, std::string_view name, float fallback) {
    const auto found = value.find(name);
    if (found == value.end()) {
        return fallback;
    }

    return readNumber(reader, "transform", *found, "must give its translations and its scales as numbers", std::numeric_limits<float>::lowest());
}

// A transition that names properties moves only those, and the transitions of single properties take precedence over it.
void StyleReader::readMotion(PropertyReader& reader, MotionStyle& motion) {
    const Invalidation none;
    if (const core::Json* value = reader.take("transition", none)) {
        const Transition transition = readTransition(reader, "transition", *value);
        const auto properties = value->is_object() ? value->find("properties") : value->end();
        if (!value->is_object() || properties == value->end()) {
            motion.transition = transition;
        } else {
            if (!properties->is_array() || properties->empty()) {
                reader.fail("transition", "must name its properties as a list such as {\"background\", \"opacity\"}");
            }

            for (const core::Json& name : *properties) {
                if (!name.is_string() || name.get_ref<const std::string&>().empty()) {
                    reader.fail("transition", "must name each of its properties, a value of every style among \"background\", \"border\", \"radius\", \"shadows\", \"outline\", \"color\", \"opacity\", \"tint\", \"transform\", \"padding\", \"margin\", \"width\" and \"height\" or a style property of the kind");
                }

                setTransition(motion, name.get_ref<const std::string&>(), transition);
            }
        }
    }

    const core::Json* value = reader.take("transitions", none);
    if (value == nullptr) {
        return;
    }

    if (!value->is_object()) {
        reader.fail("transitions", "must be a table of the transitions of single properties, such as {background = \"motion.short\"}");
    }

    for (const auto& [name, entry] : value->items()) {
        if (entry.is_object() && entry.contains("properties")) {
            reader.fail("transitions", "gives a property a transition with \"properties\", which only \"transition\" takes");
        }

        setTransition(motion, name, readTransition(reader, "transitions", entry));
    }
}

// A name that no value of every style takes names a style property of the kind, which the kind checks once it knows the style.
void StyleReader::setTransition(MotionStyle& motion, std::string_view name, const Transition& transition) {
    if (const std::optional<Transition::Property> property = core::EnumNames<Transition::Property>::fromName(name)) {
        motion.transitions[static_cast<std::size_t>(*property)] = transition;
        return;
    }

    motion.setStyleProperty(name, transition);
}

// A curve that names neither its duration nor its easing takes the `motion.medium` duration and the `motion.standard` easing of the theme.
Transition StyleReader::readTransition(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    constexpr std::string_view kProblem = "must be \"none\", a number of seconds, a duration or a spring of the theme such as \"motion.short\" or \"motion.snappy\", or a table with \"duration\", \"delay\", \"easing\" or \"spring\" and \"motion\"";
    Transition transition;
    if (value.is_string()) {
        return readTransitionText(reader, key, value.get_ref<const std::string&>());
    }

    if (value.is_number()) {
        transition.duration = readNumber(reader, key, value, kProblem, 0.0F);
        transition.easingToken = Theme::Easing::Standard;
        return transition;
    }

    if (!value.is_object()) {
        reader.fail(key, kProblem);
    }

    requireKeys(reader, key, value, {"duration", "delay", "easing", "spring", "motion", "properties"});
    if (value.contains("spring") && (value.contains("easing") || value.contains("duration"))) {
        reader.fail(key, "takes a \"duration\" and an \"easing\", or a \"spring\", which has no duration of its own");
    }

    if (const auto spring = value.find("spring"); spring != value.end()) {
        transition.timing = Transition::Timing::Spring;
        transition.spring = readSpring(reader, key, *spring, transition);
    } else {
        transition.durationToken = Theme::Duration::Medium;
        transition.easingToken = Theme::Easing::Standard;
    }

    if (const auto duration = value.find("duration"); duration != value.end()) {
        transition.durationToken.reset();
        transition.duration = readSeconds(reader, key, *duration, transition.durationToken);
    }

    if (const auto delay = value.find("delay"); delay != value.end()) {
        transition.delay = readSeconds(reader, key, *delay, transition.delayToken);
    }

    if (const auto easing = value.find("easing"); easing != value.end()) {
        transition.easingToken.reset();
        transition.easing = readEasing(reader, key, *easing, transition);
    }

    if (const auto motion = value.find("motion"); motion != value.end()) {
        const std::optional<Transition::Category> category = motion->is_string() ? core::EnumNames<Transition::Category>::fromName(motion->get_ref<const std::string&>()) : std::nullopt;
        if (!category) {
            reader.fail(key, "must give its motion as \"decorative\" or \"essential\"");
        }

        transition.category = *category;
    }

    return transition;
}

Transition StyleReader::readTransitionText(const PropertyReader& reader, std::string_view key, const std::string& text) {
    if (text == kNone) {
        return {};
    }

    const std::string_view name = text.starts_with(Theme::kMotionPrefix) ? std::string_view(text).substr(Theme::kMotionPrefix.size()) : std::string_view();
    Transition transition;
    if (const std::optional<Theme::Duration> duration = core::EnumNames<Theme::Duration>::fromName(name)) {
        transition.durationToken = duration;
        transition.easingToken = Theme::Easing::Standard;
        return transition;
    }

    if (const std::optional<Theme::Spring> spring = core::EnumNames<Theme::Spring>::fromName(name)) {
        transition.timing = Transition::Timing::Spring;
        transition.springToken = spring;
        return transition;
    }

    reader.fail(key, "must name a duration of the theme such as \"motion.short\", \"motion.medium\" or \"motion.long\", or a spring of the theme such as \"motion.snappy\" or \"motion.bouncy\"");
}

float StyleReader::readSeconds(const PropertyReader& reader, std::string_view key, const core::Json& value, std::optional<Theme::Duration>& token) {
    if (!value.is_string()) {
        return readNumber(reader, key, value, "must give its duration and its delay as a number of seconds or a duration of the theme such as \"motion.short\"", 0.0F);
    }

    const std::string& text = value.get_ref<const std::string&>();
    token = text.starts_with(Theme::kMotionPrefix) ? core::EnumNames<Theme::Duration>::fromName(std::string_view(text).substr(Theme::kMotionPrefix.size())) : std::nullopt;
    if (!token) {
        reader.fail(key, "must give its duration and its delay as a number of seconds or a duration of the theme such as \"motion.short\"");
    }

    return 0.0F;
}

// An easing is an easing of the theme or the four numbers of a cubic Bézier curve, whose x values lie from 0 to 1.
Theme::Bezier StyleReader::readEasing(const PropertyReader& reader, std::string_view key, const core::Json& value, Transition& transition) {
    constexpr std::string_view kProblem = "must give its easing as an easing of the theme such as \"motion.standard\", or as the four numbers x1, y1, x2 and y2 of a cubic Bézier curve whose x values lie from 0 to 1";
    if (value.is_string()) {
        const std::string& text = value.get_ref<const std::string&>();
        transition.easingToken = text.starts_with(Theme::kMotionPrefix) ? core::EnumNames<Theme::Easing>::fromName(std::string_view(text).substr(Theme::kMotionPrefix.size())) : std::nullopt;
        if (!transition.easingToken) {
            reader.fail(key, kProblem);
        }

        return {};
    }

    if (!value.is_array() || value.size() != 4) {
        reader.fail(key, kProblem);
    }

    std::array<float, 4> numbers{};
    for (std::size_t index = 0; index < numbers.size(); ++index) {
        numbers[index] = readNumber(reader, key, value[index], kProblem, std::numeric_limits<float>::lowest());
    }

    if (numbers[0] < 0.0F || numbers[0] > 1.0F || numbers[2] < 0.0F || numbers[2] > 1.0F) {
        reader.fail(key, kProblem);
    }

    return {.x1 = numbers[0], .y1 = numbers[1], .x2 = numbers[2], .y2 = numbers[3]};
}

// A spring is a spring of the theme or a table with its `stiffness` and its `mass` above 0 and its `damping` from 0, where a damping of 0 never settles.
Theme::SpringValues StyleReader::readSpring(const PropertyReader& reader, std::string_view key, const core::Json& value, Transition& transition) {
    constexpr std::string_view kProblem = "must give its spring as a spring of the theme such as \"motion.snappy\", or as a table with \"stiffness\" and \"mass\" above 0 and \"damping\" above 0";
    if (value.is_string()) {
        const std::string& text = value.get_ref<const std::string&>();
        transition.springToken = text.starts_with(Theme::kMotionPrefix) ? core::EnumNames<Theme::Spring>::fromName(std::string_view(text).substr(Theme::kMotionPrefix.size())) : std::nullopt;
        if (!transition.springToken) {
            reader.fail(key, kProblem);
        }

        return {};
    }

    if (!value.is_object()) {
        reader.fail(key, kProblem);
    }

    requireKeys(reader, key, value, {"stiffness", "damping", "mass"});
    Theme::SpringValues spring{.stiffness = 0.0F, .damping = 0.0F, .mass = 1.0F};
    for (const auto& [name, field] : {std::pair{std::string_view("stiffness"), &spring.stiffness}, std::pair{std::string_view("damping"), &spring.damping}, std::pair{std::string_view("mass"), &spring.mass}}) {
        if (value.contains(name)) {
            *field = readNumber(reader, key, value.at(name), kProblem, 0.0F);
        }
    }

    if (spring.stiffness <= 0.0F || spring.damping <= 0.0F || spring.mass <= 0.0F) {
        reader.fail(key, kProblem);
    }

    return spring;
}

bool StyleReader::isValueKey(std::string_view key) noexcept {
    return std::ranges::find(kValueKeys, key) != kValueKeys.end();
}

bool StyleReader::isEdgeKey(std::string_view key) noexcept {
    return core::EnumNames<PartStyle::Edge>::fromName(key).has_value();
}

bool StyleReader::isRoleKey(std::string_view key) noexcept {
    return std::ranges::find(kRoleKeys, key) != kRoleKeys.end();
}

std::optional<Style::Color> StyleReader::parseColor(const core::Json& value) {
    if (value.is_string()) {
        const std::string& text = value.get_ref<const std::string&>();
        if (const std::optional<Theme::Color> role = Theme::colorFromName(text)) {
            return Style::Color(*role);
        }

        if (text.starts_with(Theme::kPalettePrefix) && text.size() > Theme::kPalettePrefix.size()) {
            return Style::Color(Theme::PaletteColor{.name = text.substr(Theme::kPalettePrefix.size())});
        }

        const std::optional<math::Color> color = parseColorText(text);
        return color ? std::optional<Style::Color>(*color) : std::nullopt;
    }

    if (!value.is_object() || !value.contains("r") || !value.contains("g") || !value.contains("b")) {
        return std::nullopt;
    }

    std::array<float, 4> channels{0.0F, 0.0F, 0.0F, 1.0F};
    constexpr std::array<std::string_view, 4> kChannels{"r", "g", "b", "a"};
    for (const auto& [key, channel] : value.items()) {
        const auto found = std::ranges::find(kChannels, std::string_view(key));
        if (found == kChannels.end() || !channel.is_number() || !std::isfinite(channel.get<double>())) {
            return std::nullopt;
        }

        channels[static_cast<std::size_t>(found - kChannels.begin())] = std::clamp(core::JsonNumber::toFloat(channel), 0.0F, 1.0F);
    }

    return Style::Color(math::Color{channels[0], channels[1], channels[2], channels[3]});
}

// The colors of the engine are `#RRGGBB` or `#AARRGGBB`, with the alpha first, and the short forms `#RGB` and `#ARGB` repeat each digit.
std::optional<math::Color> StyleReader::parseColorText(std::string_view text) noexcept {
    if (text.starts_with("oklch(")) {
        return parseOklch(text);
    }

    if (!text.starts_with('#') || (text.size() != 4 && text.size() != 5)) {
        return math::Color::parse(text);
    }

    std::string full = "#";
    for (const char digit : text.substr(1)) {
        full += digit;
        full += digit;
    }

    return math::Color::parse(full);
}

// Reads `oklch(l c h)` or `oklch(l c h / a)`, where the lightness is from 0 to 1 or a percentage, the chroma a number and the hue in degrees, and turns the color of the perceptual space into sRGB.
std::optional<math::Color> StyleReader::parseOklch(std::string_view text) noexcept {
    if (!text.ends_with(')')) {
        return std::nullopt;
    }

    std::string_view rest = text.substr(6, text.size() - 7);
    std::array<float, 4> values{0.0F, 0.0F, 0.0F, 1.0F};
    std::size_t count = 0;
    while (count < values.size()) {
        while (!rest.empty() && (rest.front() == ' ' || (rest.front() == '/' && count == 3))) {
            rest.remove_prefix(1);
        }

        if (rest.empty()) {
            break;
        }

        float number = 0.0F;
        const auto [end, error] = fast_float::from_chars(rest.data(), rest.data() + rest.size(), number);
        if (error != std::errc{} || !std::isfinite(number)) {
            return std::nullopt;
        }

        rest.remove_prefix(static_cast<std::size_t>(end - rest.data()));
        if (!rest.empty() && rest.front() == '%') {
            number *= 0.01F;
            rest.remove_prefix(1);
        }

        values[count++] = number;
    }

    if (count < 3 || !rest.empty()) {
        return std::nullopt;
    }

    const float hue = values[2] * std::numbers::pi_v<float> / 180.0F;
    const float a = values[1] * std::cos(hue);
    const float b = values[1] * std::sin(hue);
    const float l = std::pow(values[0] + 0.3963377774F * a + 0.2158037573F * b, 3.0F);
    const float m = std::pow(values[0] - 0.1055613458F * a - 0.0638541728F * b, 3.0F);
    const float s = std::pow(values[0] - 0.0894841775F * a - 1.2914855480F * b, 3.0F);
    const math::Color linear{
        std::clamp(4.0767416621F * l - 3.3077115913F * m + 0.2309699292F * s, 0.0F, 1.0F),
        std::clamp(-1.2684380046F * l + 2.6097574011F * m - 0.3413193965F * s, 0.0F, 1.0F),
        std::clamp(-0.0041960863F * l - 0.7034186147F * m + 1.7076147010F * s, 0.0F, 1.0F),
        std::clamp(values[3], 0.0F, 1.0F),
    };
    return math::Color::fromLinear(linear);
}

Style::Color StyleReader::requireColor(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    const std::optional<Style::Color> color = parseColor(value);
    if (!color) {
        reader.fail(key, kColorProblem);
    }

    return *color;
}

std::vector<Paint> StyleReader::readPaints(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    std::vector<Paint> paints;
    if (!PropertyReader::isList(value)) {
        paints.push_back(readPaint(reader, key, value));
        return paints;
    }

    for (const core::Json& layer : value) {
        paints.push_back(readPaint(reader, key, layer));
    }

    return paints;
}

// A paint is a color, a gradient table with `gradient`, or a theme surface table with `surface`, which draws the framed image of that surface when the theme has one.
Paint StyleReader::readPaint(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    if (value.is_object() && value.contains("gradient")) {
        return Paint(readGradient(reader, key, value));
    }

    if (value.is_object() && value.contains("surface")) {
        requireKeys(reader, key, value, {"surface"});
        const core::Json& name = value.at("surface");
        const std::optional<Theme::Surface> surface = name.is_string() ? core::EnumNames<Theme::Surface>::fromName(name.get_ref<const std::string&>()) : std::nullopt;
        if (!surface) {
            reader.fail(key, "names a surface that the theme does not have, such as {surface = \"card\"}");
        }

        return Paint(*surface);
    }

    std::optional<Style::Color> color = parseColor(value);
    if (!color) {
        reader.fail(key, "must be a paint or a list of paints: a color such as \"#FF2E7D32\" or \"accent\", a gradient such as {gradient = \"linear\", stops = {\"accent\", \"accentStrong\"}}, or a theme surface such as {surface = \"card\"}");
    }

    if (const auto* role = std::get_if<Theme::Color>(&*color)) {
        return Paint(*role);
    }

    if (auto* named = std::get_if<Theme::PaletteColor>(&*color)) {
        return Paint(std::move(*named));
    }

    return Paint(std::get<math::Color>(*color));
}

// A gradient names its kind and its stops, each a color spread evenly or a table with its `color` and the share `at` where it sits, and takes an angle in degrees, a center and a radius as shares of the box.
Paint::Gradient StyleReader::readGradient(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    requireKeys(reader, key, value, {"gradient", "angle", "center", "radius", "stops"});
    Paint::Gradient gradient;
    const core::Json& kind = value.at("gradient");
    const std::optional<graphics::Gradient::Kind> found = kind.is_string() ? core::EnumNames<graphics::Gradient::Kind>::fromName(kind.get_ref<const std::string&>()) : std::nullopt;
    if (!found) {
        reader.fail(key, "must name its gradient \"linear\", \"radial\" or \"conic\"");
    }

    gradient.kind = *found;
    if (value.contains("angle")) {
        const core::Json& angle = value.at("angle");
        if (!angle.is_number() || !std::isfinite(angle.get<double>())) {
            reader.fail(key, "must give its angle in degrees");
        }

        gradient.angle = core::JsonNumber::toFloat(angle) * std::numbers::pi_v<float> / 180.0F;
    }

    if (value.contains("center")) {
        gradient.center = readPair(reader, key, value.at("center"), "must give its center as {x, y} shares of the box");
    }

    if (value.contains("radius")) {
        const core::Json& radius = value.at("radius");
        gradient.radius = radius.is_number() ? math::Vec2{core::JsonNumber::toFloat(radius), core::JsonNumber::toFloat(radius)} : readPair(reader, key, radius, "must give its radius as a share of the box or {x, y} shares");
        if (!(gradient.radius.x > 0.0F) || !(gradient.radius.y > 0.0F) || !std::isfinite(gradient.radius.x) || !std::isfinite(gradient.radius.y)) {
            reader.fail(key, "must give a radius above 0");
        }
    }

    const auto stops = value.find("stops");
    if (stops == value.end() || !PropertyReader::isList(*stops) || stops->empty()) {
        reader.fail(key, "must list its stops, such as {\"accent\", {color = \"accentStrong\", at = 0.8}}");
    }

    const float last = static_cast<float>(stops->size() - 1);
    float previous = 0.0F;
    for (std::size_t index = 0; index < stops->size(); ++index) {
        const core::Json& stop = (*stops)[index];
        Paint::Gradient::Stop entry{.offset = last > 0.0F ? static_cast<float>(index) / last : 0.0F};
        if (stop.is_object() && stop.contains("color") && !stop.contains("r")) {
            requireKeys(reader, key, stop, {"color", "at"});
            entry.color = requireColor(reader, key, stop.at("color"));
            if (stop.contains("at")) {
                const core::Json& at = stop.at("at");
                entry.offset = at.is_number() ? core::JsonNumber::toFloat(at) : -1.0F;
            }
        } else {
            entry.color = requireColor(reader, key, stop);
        }

        if (!(entry.offset >= previous) || entry.offset > 1.0F) {
            reader.fail(key, "must place its stops from 0 to 1 in order");
        }

        previous = entry.offset;
        gradient.stops.push_back(entry);
    }

    return gradient;
}

math::Vec2 StyleReader::readPair(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string_view what) {
    if (value.is_object() && value.size() == 2 && value.contains("x") && value.contains("y") && value.at("x").is_number() && value.at("y").is_number()) {
        return {core::JsonNumber::toFloat(value.at("x")), core::JsonNumber::toFloat(value.at("y"))};
    }

    if (value.is_array() && value.size() == 2 && value[0].is_number() && value[1].is_number()) {
        return {core::JsonNumber::toFloat(value[0]), core::JsonNumber::toFloat(value[1])};
    }

    reader.fail(key, what);
}

// A border is a width for every side in the theme `border` color, or a table whose `width`, `color` and `style` set every side and whose sides, `top`, `bottom`, `start`, `end`, `horizontal` and `vertical`, set their own over them. The style `none` leaves every side without width.
void StyleReader::readBorder(const PropertyReader& reader, std::string_view key, const core::Json& value, BoxStyle::Border& border) {
    if (value.is_number()) {
        border.setAll(BorderSide{.width = readNumber(reader, key, value, "must be a width or a table with \"width\", \"color\", \"style\" and the sides", 0.0F)});
        return;
    }

    if (!value.is_object()) {
        reader.fail(key, "must be a width or a table with \"width\", \"color\", \"style\" and the sides");
    }

    requireKeys(reader, key, value, {"width", "color", "style", "dash", "gap", "top", "bottom", "start", "end", "horizontal", "vertical"});
    if (value.contains("width") || value.contains("color")) {
        BorderSide side;
        if (value.contains("width")) {
            side.width = readNumber(reader, key, value.at("width"), "must give its width as a non-negative number", 0.0F);
        }

        if (value.contains("color")) {
            side.color = readPaint(reader, key, value.at("color"));
        }

        border.setAll(side);
    }

    for (const auto& [name, sides] : {std::pair{"horizontal", std::array{&border.start, &border.end}}, std::pair{"vertical", std::array{&border.top, &border.bottom}}}) {
        if (value.contains(name)) {
            const BorderSide side = readSide(reader, key, value.at(name));
            *sides[0] = side;
            *sides[1] = side;
        }
    }

    for (const auto& [name, side] : {std::pair{"top", &border.top}, std::pair{"bottom", &border.bottom}, std::pair{"start", &border.start}, std::pair{"end", &border.end}}) {
        if (value.contains(name)) {
            *side = readSide(reader, key, value.at(name));
        }
    }

    if (value.contains("dash")) {
        border.dash = readNumber(reader, key, value.at("dash"), "must give its dash as a non-negative number", 0.0F);
    }

    if (value.contains("gap")) {
        border.gap = readNumber(reader, key, value.at("gap"), "must give its gap as a non-negative number", 0.0F);
    }

    if (value.contains("style")) {
        const core::Json& style = value.at("style");
        if (style.is_string() && style.get_ref<const std::string&>() == kNone) {
            for (std::optional<BorderSide>* side : {&border.top, &border.end, &border.bottom, &border.start}) {
                *side = BorderSide{.width = 0.0F, .color = (*side) ? (*side)->color : Paint()};
            }

            return;
        }

        border.style = readBorderStyle(reader, key, style);
    }
}

BorderSide StyleReader::readSide(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    constexpr std::string_view kProblem = "must give each side as a width or a table with \"width\" and \"color\"";
    if (value.is_number()) {
        return {.width = readNumber(reader, key, value, kProblem, 0.0F)};
    }

    if (!value.is_object()) {
        reader.fail(key, kProblem);
    }

    requireKeys(reader, key, value, {"width", "color"});
    BorderSide side;
    if (value.contains("width")) {
        side.width = readNumber(reader, key, value.at("width"), kProblem, 0.0F);
    }

    if (value.contains("color")) {
        side.color = readPaint(reader, key, value.at("color"));
    }

    return side;
}

// A radius is a length, a percentage of the side such as `50%`, or a table of the corners, `topStart`, `topEnd`, `bottomStart` and `bottomEnd`, each a radius or `{x, y}` for an elliptical corner.
Corners StyleReader::readCorners(const PropertyReader& reader, std::string_view key, const core::Json& value, std::span<std::optional<Theme::Length>, 4> tokens) {
    std::ranges::fill(tokens, std::nullopt);
    if (!value.is_object()) {
        std::optional<Theme::Length> token;
        const Corners::Corner corner = readCorner(reader, key, value, token);
        std::ranges::fill(tokens, token);
        return {.topStart = corner, .topEnd = corner, .bottomEnd = corner, .bottomStart = corner};
    }

    requireKeys(reader, key, value, {"topStart", "topEnd", "bottomStart", "bottomEnd"});
    Corners corners;
    const std::array<std::pair<std::string_view, Corners::Corner*>, 4> named{{{"topStart", &corners.topStart}, {"topEnd", &corners.topEnd}, {"bottomEnd", &corners.bottomEnd}, {"bottomStart", &corners.bottomStart}}};
    for (std::size_t index = 0; index < named.size(); ++index) {
        const auto found = value.find(named[index].first);
        if (found != value.end()) {
            *named[index].second = readCorner(reader, key, *found, tokens[index]);
        }
    }

    return corners;
}

Corners::Corner StyleReader::readCorner(const PropertyReader& reader, std::string_view key, const core::Json& value, std::optional<Theme::Length>& token) {
    constexpr std::string_view kProblem = "must be a non-negative length, a percentage of the side such as \"50%\", a radius of the theme such as \"radius.medium\", or a table of the corners \"topStart\", \"topEnd\", \"bottomStart\" and \"bottomEnd\", each a radius or {x, y}";
    if (value.is_string() && !value.get_ref<const std::string&>().ends_with('%')) {
        token = Theme::LengthTokens::fromName(value.get_ref<const std::string&>());
        if (!token) {
            reader.fail(key, kProblem);
        }

        return {};
    }

    bool percent = false;
    if (const std::optional<float> radius = readRadius(value, percent)) {
        return {.x = *radius, .y = *radius, .percent = percent};
    }

    if (!value.is_object() || value.size() != 2 || !value.contains("x") || !value.contains("y")) {
        reader.fail(key, kProblem);
    }

    bool percentY = false;
    const std::optional<float> x = readRadius(value.at("x"), percent);
    const std::optional<float> y = readRadius(value.at("y"), percentY);
    if (!x || !y || percent != percentY) {
        reader.fail(key, kProblem);
    }

    return {.x = *x, .y = *y, .percent = percent};
}

std::optional<float> StyleReader::readRadius(const core::Json& value, bool& percent) noexcept {
    if (value.is_number()) {
        const float radius = core::JsonNumber::toFloat(value);
        percent = false;
        return std::isfinite(radius) && radius >= 0.0F ? std::optional(radius) : std::nullopt;
    }

    if (!value.is_string() || !value.get_ref<const std::string&>().ends_with('%')) {
        return std::nullopt;
    }

    const std::string& text = value.get_ref<const std::string&>();
    float share = 0.0F;
    const auto [end, error] = fast_float::from_chars(text.data(), text.data() + text.size() - 1, share);
    if (error != std::errc{} || end != text.data() + text.size() - 1 || !std::isfinite(share) || share < 0.0F) {
        return std::nullopt;
    }

    percent = true;
    return share;
}

// A corner shape is `round`, `cut`, `superellipse` or `continuous`, or a table with the `shape` and the `exponent` of a superellipse, which every corner takes.
void StyleReader::readCornerShape(PropertyReader& reader, BoxStyle& box) {
    const core::Json* value = reader.take("cornerShape", {});
    if (value == nullptr) {
        return;
    }

    constexpr std::string_view kProblem = "must be \"round\", \"cut\", \"superellipse\" or \"continuous\", or a table with the \"shape\" and the \"exponent\" from 1 to 32";
    const core::Json* shape = value;
    if (value->is_object()) {
        requireKeys(reader, "cornerShape", *value, {"shape", "exponent"});
        const auto exponent = value->find("exponent");
        if (exponent != value->end()) {
            const float number = exponent->is_number() ? core::JsonNumber::toFloat(*exponent) : 0.0F;
            if (!(number >= graphics2d::Box2D::kMinExponent && number <= graphics2d::Box2D::kMaxExponent)) {
                reader.fail("cornerShape", kProblem);
            }

            box.cornerExponent = number;
        }

        const auto named = value->find("shape");
        shape = named != value->end() ? &*named : nullptr;
    }

    if (shape == nullptr) {
        return;
    }

    const std::optional<graphics2d::Box2D::CornerShape> found = shape->is_string() ? core::EnumNames<graphics2d::Box2D::CornerShape>::fromName(shape->get_ref<const std::string&>()) : std::nullopt;
    if (!found) {
        reader.fail("cornerShape", kProblem);
    }

    box.cornerShape = *found;
}

// A polygon is `none`, the table of one polygon, or the way from the polygon `start` to the polygon `finish` at a `progress`.
Polygon StyleReader::readPolygon(const PropertyReader& reader, const core::Json& value) {
    if (value.is_string() && value.get_ref<const std::string&>() == kNone) {
        return {};
    }

    if (!value.is_object()) {
        reader.fail("polygon", "must be \"none\", a table of a polygon such as {kind = \"star\", points = 8, rounding = 0.2}, or a table with a polygon in \"start\", one in \"finish\" and the \"progress\" between them");
    }

    std::optional<Polygon::Description> finish;
    float progress = 0.0F;
    const bool moving = value.contains("start") || value.contains("finish");
    if (moving) {
        requireKeys(reader, "polygon", value, {"start", "finish", "progress"});
        if (!value.contains("start") || !value.contains("finish")) {
            reader.fail("polygon", "must give the polygons at both ends of its way, \"start\" and \"finish\"");
        }

        finish = readPolygonEnd(reader, value.at("finish"));
        progress = value.contains("progress") ? readNumber(reader, "polygon", value.at("progress"), "must give its \"progress\" as a number", std::numeric_limits<float>::lowest()) : 0.0F;
    }

    // The polygon checks its own values, whose sentence tells what is wrong with them.
    Polygon::Description start = readPolygonEnd(reader, moving ? value.at("start") : value);
    std::string problem;
    try {
        return finish ? Polygon(std::move(start), std::move(*finish), progress) : Polygon(std::move(start));
    } catch (const std::invalid_argument& refused) {
        problem = refused.what();
    }

    throw std::invalid_argument(std::format("{} describes no polygon. {}", PropertyReader::describeProperty(reader.getQualifiedName("polygon")), problem));
}

Polygon::Description StyleReader::readPolygonEnd(const PropertyReader& reader, const core::Json& value) {
    using Kind = math::RoundedPolygon2D::Kind;
    if (!value.is_object()) {
        reader.fail("polygon", "must give each polygon as a table such as {kind = \"star\", points = 8, rounding = 0.2}");
    }

    requireKeys(reader, "polygon", value, {"kind", "points", "innerRadius", "rounding", "innerRounding", "smoothing", "rotation", "vertices"});
    Polygon::Description polygon;
    if (value.contains("kind")) {
        const core::Json& kind = value.at("kind");
        const std::optional<Kind> found = kind.is_string() ? core::EnumNames<Kind>::fromName(kind.get_ref<const std::string&>()) : std::nullopt;
        if (!found) {
            reader.fail("polygon", "must name its kind \"regular\", \"star\", \"circle\", \"rectangle\", \"pill\" or \"custom\"");
        }

        polygon.kind = *found;
    }

    if (value.contains("points")) {
        const core::Json& points = value.at("points");
        const float number = readNumber(reader, "polygon", points, "must give its \"points\" as a whole number", 0.0F);
        if (number != std::floor(number) || number > static_cast<float>(math::RoundedPolygon2D::kMaxPoints)) {
            reader.fail("polygon", std::format("must give its \"points\" as a whole number from {} to {}", math::RoundedPolygon2D::kMinPoints, math::RoundedPolygon2D::kMaxPoints));
        }

        polygon.points = static_cast<int>(number);
    }

    constexpr float kAny = std::numeric_limits<float>::lowest();
    for (const auto& [field, target] : {std::pair{"innerRadius", &polygon.innerRadius}, std::pair{"rounding", &polygon.rounding}, std::pair{"smoothing", &polygon.smoothing}, std::pair{"rotation", &polygon.rotation}}) {
        if (value.contains(field)) {
            *target = readNumber(reader, "polygon", value.at(field), std::format("must give its \"{}\" as a number", field), kAny);
        }
    }

    if (value.contains("innerRounding")) {
        polygon.innerRounding = readNumber(reader, "polygon", value.at("innerRounding"), "must give its \"innerRounding\" as a number", kAny);
    }

    if (value.contains("vertices")) {
        const core::Json& vertices = value.at("vertices");
        if (!PropertyReader::isList(vertices)) {
            reader.fail("polygon", kVertexProblem);
        }

        for (const core::Json& vertex : vertices) {
            polygon.vertices.push_back(readVertex(reader, vertex));
        }
    }

    return polygon;
}

math::RoundedPolygon2D::Vertex StyleReader::readVertex(const PropertyReader& reader, const core::Json& value) {
    if (!value.is_object() || !value.contains("x") || !value.contains("y")) {
        reader.fail("polygon", kVertexProblem);
    }

    requireKeys(reader, "polygon", value, {"x", "y", "rounding", "smoothing"});
    constexpr float kAny = std::numeric_limits<float>::lowest();
    math::RoundedPolygon2D::Vertex vertex;
    vertex.position = {readNumber(reader, "polygon", value.at("x"), kVertexProblem, kAny), readNumber(reader, "polygon", value.at("y"), kVertexProblem, kAny)};
    for (const auto& [field, target] : {std::pair{"rounding", &vertex.rounding}, std::pair{"smoothing", &vertex.smoothing}}) {
        if (value.contains(field)) {
            *target = readNumber(reader, "polygon", value.at(field), kVertexProblem, kAny);
        }
    }

    return vertex;
}

std::vector<Shadow> StyleReader::readShadows(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    constexpr std::string_view kProblem = "must be a list of shadows, each a table with \"x\", \"y\", \"blur\", \"spread\", \"color\" and \"inset\"";
    if (!PropertyReader::isList(value)) {
        reader.fail(key, kProblem);
    }

    std::vector<Shadow> shadows;
    for (const core::Json& entry : value) {
        if (!entry.is_object()) {
            reader.fail(key, kProblem);
        }

        requireKeys(reader, key, entry, {"x", "y", "blur", "spread", "color", "inset"});
        Shadow shadow;
        for (const auto& [name, field, minimum] : {std::tuple{"x", &shadow.x, -1.0e9F}, std::tuple{"y", &shadow.y, -1.0e9F}, std::tuple{"blur", &shadow.blur, 0.0F}, std::tuple{"spread", &shadow.spread, -1.0e9F}}) {
            if (entry.contains(name)) {
                *field = readNumber(reader, key, entry.at(name), kProblem, minimum);
            }
        }

        if (entry.contains("color")) {
            shadow.color = requireColor(reader, key, entry.at("color"));
        }

        if (entry.contains("inset")) {
            if (!entry.at("inset").is_boolean()) {
                reader.fail(key, kProblem);
            }

            shadow.inset = entry.at("inset").get<bool>();
        }

        shadows.push_back(shadow);
    }

    return shadows;
}

BoxStyle::Outline StyleReader::readOutline(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    constexpr std::string_view kProblem = "must be a width or a table with \"width\", \"color\", \"style\" and \"offset\"";
    BoxStyle::Outline outline;
    if (value.is_number()) {
        outline.width = readNumber(reader, key, value, kProblem, 0.0F);
        return outline;
    }

    if (!value.is_object()) {
        reader.fail(key, kProblem);
    }

    requireKeys(reader, key, value, {"width", "color", "style", "offset"});
    if (value.contains("width")) {
        outline.width = readNumber(reader, key, value.at("width"), kProblem, 0.0F);
    }

    if (value.contains("color")) {
        outline.color = requireColor(reader, key, value.at("color"));
    }

    if (value.contains("style")) {
        outline.style = readBorderStyle(reader, key, value.at("style"));
    }

    if (value.contains("offset")) {
        outline.offset = readNumber(reader, key, value.at("offset"), kProblem, -1.0e9F);
    }

    return outline;
}

// Edges are one length for every side, two for the vertical and the horizontal sides, four from the top clockwise in the direction of the node, or a table of the sides it sets, `top`, `bottom`, `start`, `end`, `horizontal` and `vertical`, or the physical `left` and `right`. Each length is a number or a space of the theme, such as `space.medium`.
Edges StyleReader::readEdges(const PropertyReader& reader, std::string_view key, const core::Json& value, bool negative, std::span<std::optional<Theme::Length>, 4> tokens) {
    const std::string problem = negative ? "must be one, two or four numbers or spaces of the theme such as \"space.medium\", or a table of sides such as \"top\" and \"start\"" : "must be one, two or four non-negative numbers or spaces of the theme such as \"space.medium\", or a table of sides such as \"top\" and \"start\"";
    const float minimum = negative ? -1.0e9F : 0.0F;
    std::ranges::fill(tokens, std::nullopt);
    if (value.is_number() || value.is_string()) {
        std::optional<Theme::Length> token;
        const float length = readLength(reader, key, value, problem, minimum, token);
        std::ranges::fill(tokens, token);
        return Edges::all(length);
    }

    if (value.is_array() && value.size() == 2) {
        const float vertical = readLength(reader, key, value[0], problem, minimum, tokens[0]);
        const float horizontal = readLength(reader, key, value[1], problem, minimum, tokens[1]);
        tokens[2] = tokens[0];
        tokens[3] = tokens[1];
        return Edges::symmetric(horizontal, vertical);
    }

    if (value.is_array() && value.size() == 4) {
        Edges edges;
        const std::array<float*, 4> sides{&edges.top, &edges.end, &edges.bottom, &edges.start};
        for (std::size_t index = 0; index < sides.size(); ++index) {
            *sides[index] = readLength(reader, key, value[index], problem, minimum, tokens[index]);
        }

        return edges;
    }

    if (!value.is_object()) {
        reader.fail(key, problem);
    }

    requireKeys(reader, key, value, {"top", "bottom", "start", "end", "left", "right", "horizontal", "vertical"});
    const bool logical = value.contains("start") || value.contains("end");
    const bool physical = value.contains("left") || value.contains("right");
    if (logical && physical) {
        reader.fail(key, "sets either \"start\" and \"end\" or \"left\" and \"right\", never both");
    }

    Edges edges{.physical = physical};
    edges.top = readEdge(reader, key, value, {"top", "vertical"}, problem, minimum, tokens[0]);
    edges.end = readEdge(reader, key, value, {physical ? "right" : "end", "horizontal"}, problem, minimum, tokens[1]);
    edges.bottom = readEdge(reader, key, value, {"bottom", "vertical"}, problem, minimum, tokens[2]);
    edges.start = readEdge(reader, key, value, {physical ? "left" : "start", "horizontal"}, problem, minimum, tokens[3]);
    return edges;
}

// A side takes its own value, or the value of its axis, or zero.
float StyleReader::readEdge(const PropertyReader& reader, std::string_view key, const core::Json& value, std::pair<std::string_view, std::string_view> names, std::string_view problem, float minimum, std::optional<Theme::Length>& token) {
    const auto own = value.find(names.first);
    const auto found = own != value.end() ? own : value.find(names.second);
    return found != value.end() ? readLength(reader, key, *found, problem, minimum, token) : 0.0F;
}

float StyleReader::readNumber(const PropertyReader& reader, std::string_view key, const core::Json& value, std::string_view problem, float minimum) {
    if (!value.is_number() || !std::isfinite(value.get<double>()) || core::JsonNumber::toFloat(value) < minimum) {
        reader.fail(key, problem);
    }

    return core::JsonNumber::toFloat(value);
}

graphics2d::Box2D::BorderStyle StyleReader::readBorderStyle(const PropertyReader& reader, std::string_view key, const core::Json& value) {
    const std::optional<graphics2d::Box2D::BorderStyle> style = value.is_string() ? core::EnumNames<graphics2d::Box2D::BorderStyle>::fromName(value.get_ref<const std::string&>()) : std::nullopt;
    if (!style) {
        reader.fail(key, "must give its style as \"solid\", \"dashed\" or \"dotted\"");
    }

    return *style;
}

void StyleReader::requireKeys(const PropertyReader& reader, std::string_view key, const core::Json& value, std::initializer_list<std::string_view> known) {
    for (const auto& [name, ignored] : value.items()) {
        if (std::ranges::find(known, std::string_view(name)) == known.end()) {
            reader.fail(key, std::format("has the unknown key \"{}\"", name));
        }
    }
}

} // namespace haylen::ui
