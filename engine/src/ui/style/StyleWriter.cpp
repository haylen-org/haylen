#include "ui/style/StyleWriter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <numbers>
#include <tuple>
#include <utility>
#include <variant>

#include "haylen/2d/graphics/Glass2D.hpp"
#include "ui/style/StyleReader.hpp"

namespace haylen::ui {

core::Json StyleWriter::write(const StyleBlock& block) {
    core::Json out = core::Json::object();
    writeBox(block.box, out);
    writeText(block.text, out);
    writeEffects(block.effects, out);
    writeMotion(block.motion, out);
    writeProperties(block.properties, out);
    return out;
}

void StyleWriter::writeProperties(const std::vector<StyleBlock::PropertyValue>& properties, core::Json& out) {
    if (properties.empty()) {
        return;
    }

    core::Json values = core::Json::object();
    for (const auto& [name, value] : properties) {
        const auto* color = std::get_if<Style::Color>(&value);
        values[name] = color != nullptr ? writeColor(*color) : core::Json(std::get<float>(value));
    }

    out["properties"] = std::move(values);
}

void StyleWriter::writeBox(const BoxStyle& box, core::Json& out) {
    if (box.background) {
        const std::vector<Paint>& paints = *box.background;
        core::Json layers = core::Json::array();
        for (const Paint& paint : paints) {
            layers.push_back(writePaint(paint));
        }

        out["background"] = paints.size() == 1 ? layers.front() : layers;
    }

    const BoxStyle::Border& border = box.border;
    if (border.top || border.end || border.bottom || border.start || border.style || border.dash || border.gap) {
        out["border"] = writeBorder(border);
    }

    if (box.borderAlign) {
        out["borderAlign"] = core::EnumNames<graphics2d::Box2D::BorderAlign>::name(*box.borderAlign);
    }

    if (box.radius) {
        out["radius"] = writeCorners(*box.radius, slots(box, BoxStyle::Slot::RadiusTopStart));
    }

    if (box.cornerExponent) {
        core::Json shape = {{"exponent", *box.cornerExponent}};
        if (box.cornerShape) {
            shape["shape"] = core::EnumNames<graphics2d::Box2D::CornerShape>::name(*box.cornerShape);
        }

        out["cornerShape"] = shape;
    } else if (box.cornerShape) {
        out["cornerShape"] = core::EnumNames<graphics2d::Box2D::CornerShape>::name(*box.cornerShape);
    }

    if (box.polygon) {
        out["polygon"] = writePolygon(*box.polygon);
    }

    if (box.shadows) {
        core::Json shadows = core::Json::array();
        for (const Shadow& shadow : *box.shadows) {
            shadows.push_back(core::Json{{"x", shadow.x}, {"y", shadow.y}, {"blur", shadow.blur}, {"spread", shadow.spread}, {"color", writeColor(shadow.color)}, {"inset", shadow.inset}});
        }

        out["shadows"] = shadows;
    }

    if (box.elevation) {
        out["elevation"] = *box.elevation;
    }

    if (box.outline) {
        out["outline"] = writeOutline(*box.outline);
    }

    if (box.padding) {
        out["padding"] = writeEdges(*box.padding, slots(box, BoxStyle::Slot::PaddingTop));
    }

    if (box.margin) {
        out["margin"] = writeEdges(*box.margin, slots(box, BoxStyle::Slot::MarginTop));
    }

    const std::array<std::tuple<std::string_view, const std::optional<float>*, BoxStyle::Slot>, 6> sizes{{{"width", &box.width, BoxStyle::Slot::Width}, {"height", &box.height, BoxStyle::Slot::Height}, {"minWidth", &box.minWidth, BoxStyle::Slot::MinWidth}, {"maxWidth", &box.maxWidth, BoxStyle::Slot::MaxWidth}, {"minHeight", &box.minHeight, BoxStyle::Slot::MinHeight}, {"maxHeight", &box.maxHeight, BoxStyle::Slot::MaxHeight}}};
    for (const auto& [key, size, slot] : sizes) {
        if (*size) {
            out[std::string(key)] = writeLength(**size, box.tokens[static_cast<std::size_t>(slot)]);
        }
    }
}

void StyleWriter::writeText(const TextStyle& text, core::Json& out) {
    if (text.color) {
        out["color"] = writeColor(*text.color);
    }

    if (text.font) {
        out["font"] = *text.font;
    }

    if (text.size) {
        out["size"] = *text.size;
    }

    if (text.bold) {
        out["bold"] = *text.bold;
    }

    if (text.italic) {
        out["italic"] = *text.italic;
    }
}

void StyleWriter::writeEffects(const Effects& effects, core::Json& out) {
    if (effects.opacity) {
        out["opacity"] = *effects.opacity;
    }

    if (effects.tint) {
        out["tint"] = writeColor(*effects.tint);
    }

    // A style writes its move and its scale together, so a block that sets one of them writes the other at the value that changes nothing.
    if (effects.translate || effects.scale) {
        const math::Vec2 translate = effects.translate.value_or(math::Vec2{});
        const math::Vec2 scale = effects.scale.value_or(math::Vec2{1.0F, 1.0F});
        core::Json transform = {{"translateX", translate.x}, {"translateY", translate.y}};
        if (scale.x == scale.y) {
            transform["scale"] = scale.x;
        } else {
            transform["scaleX"] = scale.x;
            transform["scaleY"] = scale.y;
        }

        out["transform"] = transform;
    }

    if (effects.filter) {
        out["filter"] = writeFilter(*effects.filter);
    }

    if (effects.backdrop) {
        out["backdrop"] = writeBackdrop(*effects.backdrop);
    }

    if (effects.blendMode) {
        out["blendMode"] = core::EnumNames<graphics::BlendMode::Type>::name(*effects.blendMode);
    }

    if (effects.mask) {
        out["mask"] = writeMask(*effects.mask);
    }

    if (effects.clip) {
        out["clip"] = core::EnumNames<Effects::Clip>::name(*effects.clip);
    }
}

void StyleWriter::writeMotion(const MotionStyle& motion, core::Json& out) {
    if (motion.transition) {
        out["transition"] = writeTransition(*motion.transition);
    }

    core::Json transitions = core::Json::object();
    for (std::size_t index = 0; index < motion.transitions.size(); ++index) {
        if (const std::optional<Transition>& transition = motion.transitions[index]) {
            transitions[std::string(core::EnumNames<Transition::Property>::name(static_cast<Transition::Property>(index)))] = writeTransition(*transition);
        }
    }

    for (const auto& [name, transition] : motion.styleProperties) {
        transitions[name] = writeTransition(transition);
    }

    if (!transitions.empty()) {
        out["transitions"] = transitions;
    }
}

core::Json StyleWriter::writeColor(const Style::Color& color) {
    if (const auto* role = std::get_if<Theme::Color>(&color)) {
        return Theme::colorName(*role);
    }

    if (const auto* named = std::get_if<Theme::PaletteColor>(&color)) {
        return std::string(Theme::kPalettePrefix) + named->name;
    }

    return writeLiteral(std::get<math::Color>(color));
}

// A color that eight bits a channel hold reads as `#AARRGGBB`, and any other one as its channels from 0 to 1, so the table keeps every color exactly.
core::Json StyleWriter::writeLiteral(math::Color color) {
    const std::string hex = color.toHex();
    if (math::Color::parse(hex) == color) {
        return hex;
    }

    return {{"r", color.r}, {"g", color.g}, {"b", color.b}, {"a", color.a}};
}

core::Json StyleWriter::writePaint(const Paint& paint) {
    if (const math::Color* color = paint.findColor()) {
        return writeLiteral(*color);
    }

    if (const Theme::Color* role = paint.findRole()) {
        return Theme::colorName(*role);
    }

    if (const Theme::PaletteColor* named = paint.findPaletteColor()) {
        return std::string(Theme::kPalettePrefix) + named->name;
    }

    if (const Paint::Gradient* gradient = paint.findGradient()) {
        return writeGradient(*gradient);
    }

    if (const Theme::Surface* surface = paint.findSurface()) {
        return {{"surface", core::EnumNames<Theme::Surface>::name(*surface)}};
    }

    return nullptr;
}

core::Json StyleWriter::writeGradient(const Paint::Gradient& gradient) {
    core::Json stops = core::Json::array();
    for (const Paint::Gradient::Stop& stop : gradient.stops) {
        stops.push_back(core::Json{{"color", writeColor(stop.color)}, {"at", stop.offset}});
    }

    core::Json out = {{"gradient", core::EnumNames<graphics::Gradient::Kind>::name(gradient.kind)}, {"stops", stops}};
    const Paint::Gradient plain;
    if (gradient.angle != plain.angle) {
        out["angle"] = gradient.angle * 180.0F / std::numbers::pi_v<float>;
    }

    if (gradient.center != plain.center) {
        out["center"] = {{"x", gradient.center.x}, {"y", gradient.center.y}};
    }

    if (gradient.radius != plain.radius) {
        out["radius"] = {{"x", gradient.radius.x}, {"y", gradient.radius.y}};
    }

    return out;
}

core::Json StyleWriter::writePolygon(const Polygon& polygon) {
    if (polygon.getShape() == nullptr) {
        return StyleReader::kNone;
    }

    if (!polygon.getFinish()) {
        return writePolygonEnd(polygon.getStart());
    }

    return {{"start", writePolygonEnd(polygon.getStart())}, {"finish", writePolygonEnd(*polygon.getFinish())}, {"progress", polygon.getProgress()}};
}

core::Json StyleWriter::writePolygonEnd(const Polygon::Description& polygon) {
    using Kind = math::RoundedPolygon2D::Kind;
    core::Json out = {{"kind", core::EnumNames<Kind>::name(polygon.kind)}, {"rounding", polygon.rounding}, {"smoothing", polygon.smoothing}, {"rotation", polygon.rotation}};
    if (polygon.kind == Kind::Regular || polygon.kind == Kind::Star) {
        out["points"] = polygon.points;
    }

    if (polygon.kind == Kind::Star) {
        out["innerRadius"] = polygon.innerRadius;
        if (polygon.innerRounding) {
            out["innerRounding"] = *polygon.innerRounding;
        }
    }

    if (polygon.kind != Kind::Custom) {
        return out;
    }

    core::Json vertices = core::Json::array();
    for (const math::RoundedPolygon2D::Vertex& vertex : polygon.vertices) {
        core::Json written = {{"x", vertex.position.x}, {"y", vertex.position.y}};
        if (vertex.rounding) {
            written["rounding"] = *vertex.rounding;
        }

        if (vertex.smoothing) {
            written["smoothing"] = *vertex.smoothing;
        }

        vertices.push_back(std::move(written));
    }

    out["vertices"] = std::move(vertices);
    return out;
}

// A border whose four sides agree reads as one width and color, and any other one side by side.
core::Json StyleWriter::writeBorder(const BoxStyle::Border& border) {
    core::Json out = core::Json::object();
    const bool even = border.top && border.top == border.end && border.top == border.bottom && border.top == border.start;
    if (even) {
        out = writeSide(*border.top);
    } else {
        for (const auto& [name, side] : {std::pair{"top", &border.top}, std::pair{"end", &border.end}, std::pair{"bottom", &border.bottom}, std::pair{"start", &border.start}}) {
            if (*side) {
                out[name] = writeSide(**side);
            }
        }
    }

    if (border.style) {
        out["style"] = core::EnumNames<graphics2d::Box2D::BorderStyle>::name(*border.style);
    }

    if (border.dash) {
        out["dash"] = *border.dash;
    }

    if (border.gap) {
        out["gap"] = *border.gap;
    }

    return out;
}

core::Json StyleWriter::writeSide(const BorderSide& side) {
    core::Json out = {{"width", side.width}};
    if (!side.color.isNone()) {
        out["color"] = writePaint(side.color);
    }

    return out;
}

core::Json StyleWriter::writeCorners(const Corners& corners, std::span<const std::optional<Theme::Length>, 4> tokens) {
    const std::array<std::pair<std::string_view, const Corners::Corner*>, 4> named{{{"topStart", &corners.topStart}, {"topEnd", &corners.topEnd}, {"bottomEnd", &corners.bottomEnd}, {"bottomStart", &corners.bottomStart}}};
    const bool even = std::ranges::all_of(named, [&](const auto& entry) { return *entry.second == corners.topStart; }) && std::ranges::all_of(tokens, [&](const auto& token) { return token == tokens[0]; });
    if (even) {
        return writeCorner(corners.topStart, tokens[0]);
    }

    core::Json out = core::Json::object();
    for (std::size_t index = 0; index < named.size(); ++index) {
        out[std::string(named[index].first)] = writeCorner(*named[index].second, tokens[index]);
    }

    return out;
}

core::Json StyleWriter::writeCorner(const Corners::Corner& corner, const std::optional<Theme::Length>& token) {
    if (token) {
        return Theme::LengthTokens::name(*token);
    }

    if (corner.x == corner.y) {
        return writeRadius(corner.x, corner.percent);
    }

    return {{"x", writeRadius(corner.x, corner.percent)}, {"y", writeRadius(corner.y, corner.percent)}};
}

core::Json StyleWriter::writeRadius(float radius, bool percent) {
    if (percent) {
        return std::format("{}%", radius);
    }

    return radius;
}

// Physical edges read as their four sides by name, even edges as one length, edges whose opposite sides agree as the vertical and the horizontal length, and any other edges as four lengths from the top clockwise.
core::Json StyleWriter::writeEdges(const Edges& edges, std::span<const std::optional<Theme::Length>, 4> tokens) {
    const std::array<float, 4> sides{edges.top, edges.end, edges.bottom, edges.start};
    if (edges.physical) {
        return {{"top", writeLength(edges.top, tokens[0])}, {"right", writeLength(edges.end, tokens[1])}, {"bottom", writeLength(edges.bottom, tokens[2])}, {"left", writeLength(edges.start, tokens[3])}};
    }

    const bool even = std::ranges::all_of(sides, [&](float side) { return side == sides[0]; }) && std::ranges::all_of(tokens, [&](const auto& token) { return token == tokens[0]; });
    if (even) {
        return writeLength(sides[0], tokens[0]);
    }

    if (sides[0] == sides[2] && sides[1] == sides[3] && tokens[0] == tokens[2] && tokens[1] == tokens[3]) {
        return core::Json::array({writeLength(sides[0], tokens[0]), writeLength(sides[1], tokens[1])});
    }

    core::Json out = core::Json::array();
    for (std::size_t index = 0; index < sides.size(); ++index) {
        out.push_back(writeLength(sides[index], tokens[index]));
    }

    return out;
}

core::Json StyleWriter::writeLength(float length, const std::optional<Theme::Length>& token) {
    if (token) {
        return Theme::LengthTokens::name(*token);
    }

    return length;
}

core::Json StyleWriter::writeOutline(const BoxStyle::Outline& outline) {
    return {{"width", outline.width}, {"color", writeColor(outline.color)}, {"style", core::EnumNames<graphics2d::Box2D::BorderStyle>::name(outline.style)}, {"offset", outline.offset}};
}

// A transition of no motion reads as `none`, a spring as the spring of the theme it names or its numbers, and a curve as its duration, its easing and its delay, each the motion token it names or its numbers.
core::Json StyleWriter::writeTransition(const Transition& transition) {
    if (transition == Transition{}) {
        return StyleReader::kNone;
    }

    core::Json out = core::Json::object();
    if (transition.timing == Transition::Timing::Spring) {
        if (transition.springToken) {
            out["spring"] = toMotionName(core::EnumNames<Theme::Spring>::name(*transition.springToken));
        } else {
            out["spring"] = {{"stiffness", transition.spring.stiffness}, {"damping", transition.spring.damping}, {"mass", transition.spring.mass}};
        }
    } else {
        if (transition.durationToken) {
            out["duration"] = toMotionName(core::EnumNames<Theme::Duration>::name(*transition.durationToken));
        } else {
            out["duration"] = transition.duration;
        }

        if (transition.easingToken) {
            out["easing"] = toMotionName(core::EnumNames<Theme::Easing>::name(*transition.easingToken));
        } else {
            out["easing"] = core::Json::array({transition.easing.x1, transition.easing.y1, transition.easing.x2, transition.easing.y2});
        }
    }

    if (transition.delayToken) {
        out["delay"] = toMotionName(core::EnumNames<Theme::Duration>::name(*transition.delayToken));
    } else if (transition.delay != 0.0F) {
        out["delay"] = transition.delay;
    }

    if (transition.category != Transition::Category::Decorative) {
        out["motion"] = core::EnumNames<Transition::Category>::name(transition.category);
    }

    return out;
}

core::Json StyleWriter::writeFilter(std::span<const Effects::FilterFunction> functions) {
    core::Json out = core::Json::array();
    for (const Effects::FilterFunction& entry : functions) {
        const graphics2d::Filter2D::Function& function = entry.function;
        const std::string name(core::EnumNames<graphics2d::Filter2D::Kind>::name(function.kind));
        if (function.kind == graphics2d::Filter2D::Kind::DropShadow) {
            core::Json shadow = {{"x", function.shadow.offset.x}, {"y", function.shadow.offset.y}, {"blur", function.shadow.blur}};
            if (entry.shadowColor) {
                shadow["color"] = writeColor(*entry.shadowColor);
            }

            out.push_back(core::Json{{name, shadow}});
        } else if (function.kind == graphics2d::Filter2D::Kind::ColorMatrix) {
            out.push_back(core::Json{{name, function.matrix.values}});
        } else if (function.map) {
            out.push_back(core::Json{{name, writeBlurMap(*function.map, entry.blurImage)}});
        } else {
            out.push_back(core::Json{{name, function.amount}});
        }
    }

    return out;
}

// The map gives only the values that its kind reads.
core::Json StyleWriter::writeBlurMap(const graphics2d::BlurMap2D& map, std::string_view image) {
    using Map = graphics2d::BlurMap2D;
    core::Json stops = core::Json::array();
    for (const Map::Stop& stop : std::span(map.stops).first(map.stopCount)) {
        stops.push_back(core::Json::array({stop.offset, stop.radius}));
    }

    core::Json out = {{"kind", core::EnumNames<Map::Kind>::name(map.kind)}, {"edge", core::EnumNames<Map::Edge>::name(map.edge)}, {"stops", stops}};
    if (map.kind == Map::Kind::Linear) {
        out["from"] = {{"x", map.from.x}, {"y", map.from.y}};
        out["to"] = {{"x", map.to.x}, {"y", map.to.y}};
    } else if (map.kind == Map::Kind::Radial) {
        out["center"] = {{"x", map.center.x}, {"y", map.center.y}};
        out["reach"] = {{"x", map.reach.x}, {"y", map.reach.y}};
    } else {
        out["image"] = image;
    }

    return out;
}

// A backdrop of the glass that changes nothing reads as `glass`, any other glass as the table of its values, and a backdrop without glass as its filter functions.
core::Json StyleWriter::writeBackdrop(const Effects::Backdrop& backdrop) {
    if (!backdrop.glass) {
        return writeFilter(backdrop.filter);
    }

    const graphics2d::Glass2D& glass = *backdrop.glass;
    if (glass == graphics2d::Glass2D{} && !backdrop.tint) {
        return StyleReader::kGlass;
    }

    core::Json out = {{"blur", glass.blur}, {"saturation", glass.saturation}, {"brightness", glass.brightness}, {"rim", glass.rim}, {"rimWidth", glass.rimWidth}, {"refraction", glass.refraction}};
    if (glass.blurMap) {
        out["blur"] = writeBlurMap(*glass.blurMap, backdrop.blurImage);
    }

    if (backdrop.tint) {
        out["tint"] = writeColor(*backdrop.tint);
    }

    return out;
}

core::Json StyleWriter::writeMask(const Effects::Mask& mask) {
    core::Json out = mask.gradient ? writeGradient(*mask.gradient) : core::Json{{"image", mask.image}};
    out["mode"] = core::EnumNames<graphics2d::Renderer2D::MaskMode>::name(mask.mode);
    return out;
}

std::span<const std::optional<Theme::Length>, 4> StyleWriter::slots(const BoxStyle& box, BoxStyle::Slot first) noexcept {
    return std::span<const std::optional<Theme::Length>, 4>(box.tokens.data() + static_cast<std::size_t>(first), 4);
}

std::string StyleWriter::toMotionName(std::string_view name) {
    return std::string(Theme::kMotionPrefix) + std::string(name);
}

} // namespace haylen::ui
