#include "ui/style/StyleResolver.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "ui/Widgets.hpp"

namespace haylen::ui {

StyleKey StyleResolver::Layers::getKeys() const noexcept {
    StyleKey keys;
    visit([&keys](const ComponentStyle& style) { keys |= style.getKeys(); });
    return keys;
}

std::uint8_t StyleResolver::Layers::getReach(StyleKey from, StyleKey to) const noexcept {
    std::uint8_t reach = 0;
    visit([&](const ComponentStyle& style) { reach |= style.getReach(from, to); });
    return reach;
}

// The node resolves first, so each part that sets no text color of its own takes that of the node, and the text values of the node become the theme roles of the nodes inside it.
void StyleResolver::resolve(Context& context, const Layers& layers, std::span<const std::string> parts, StyleKey key, ResolvedStyle& out) {
    std::vector<ResolvedStyle::Part>& resolved = out.getParts();
    resolved.resize(parts.size() + 1);

    StyleBlock values;
    layers.visit([&](const ComponentStyle& style) { style.getNode().applyTo(values, key); });
    flatten(context, values, resolved.front());
    out.setTextRoles(values.text.isEmpty() ? nullptr : makeTextRoles(context, values.text));

    for (std::size_t index = 0; index < parts.size(); ++index) {
        StyleBlock partValues;
        const std::string_view name = parts[index];
        layers.visit([&](const ComponentStyle& style) { applyPart(style, name, key, partValues); });
        ResolvedStyle::Part& part = resolved[index + 1];
        flatten(context, partValues, part);
        if (!part.textColor) {
            part.textColor = resolved.front().textColor;
        }
    }
}

void StyleResolver::applyPart(const ComponentStyle& style, std::string_view part, StyleKey key, StyleBlock& values) {
    if (const PartStyle* found = style.findPart(part)) {
        found->applyTo(values, key);
    }
}

math::Color StyleResolver::toColor(const Context& context, const Style::Color& color) noexcept {
    if (const auto* own = std::get_if<math::Color>(&color)) {
        return *own;
    }

    return context.getColor(std::get<Theme::Color>(color));
}

void StyleResolver::flatten(Context& context, const StyleBlock& values, ResolvedStyle::Part& out) {
    const BoxStyle& box = values.box;
    const bool rightToLeft = context.isRightToLeft();
    writeBackground(context, box, out);
    writeBorder(context, box, out);
    writeShadows(context, box, out);

    out.radius = box.radius.value_or(Corners{});
    for (graphics2d::Box2D::Corner& corner : out.box.corners) {
        corner.shape = box.cornerShape.value_or(graphics2d::Box2D::CornerShape::Round);
        corner.exponent = box.cornerExponent.value_or(graphics2d::Box2D::kDefaultExponent);
    }

    out.box.outline = {};
    if (box.outline) {
        out.box.outline = {.width = box.outline->width, .color = toColor(context, box.outline->color), .style = box.outline->style, .offset = box.outline->offset};
    }

    out.padding = box.padding ? std::optional(box.padding->resolve(rightToLeft)) : std::nullopt;
    out.margin = box.margin ? std::optional(box.margin->resolve(rightToLeft)) : std::nullopt;
    out.width = box.width;
    out.height = box.height;
    out.minWidth = box.minWidth;
    out.maxWidth = box.maxWidth;
    out.minHeight = box.minHeight;
    out.maxHeight = box.maxHeight;
    out.textColor = values.text.color ? std::optional(toColor(context, *values.text.color)) : std::nullopt;
    out.opacity = values.effects.opacity.value_or(1.0F);
    out.tint = values.effects.tint ? toColor(context, *values.effects.tint) : math::Color::white();
}

// The color layers blend from the bottom one up, each over the color below it by its alpha, the first one as it is, and the first surface layer splits them. The image of a theme surface frames the box when the theme has one, the top one that it has, the colors under the surface layers fill the box or tint that image, and the colors over them paint over the image and paint nothing without one. A gradient layer paints over the color of the box.
void StyleResolver::writeBackground(Context& context, const BoxStyle& box, ResolvedStyle::Part& out) {
    std::optional<math::Color> under;
    std::optional<math::Color> over;
    bool surfaced = false;
    out.image = nullptr;
    out.box.background.gradient.reset();
    const std::span<const Paint> layers = box.background ? std::span<const Paint>(*box.background) : std::span<const Paint>();
    for (const Paint& layer : layers) {
        if (const Theme::Surface* surface = layer.findSurface()) {
            surfaced = true;
            out.image = context.getSurface(*surface) != nullptr ? context.getSurface(*surface) : out.image;
        } else if (const Paint::Gradient* gradient = layer.findGradient()) {
            out.box.background.gradient = toGradient(context, *gradient);
        } else {
            const math::Color shown = layer.findColor() != nullptr ? *layer.findColor() : context.getColor(*layer.findRole());
            std::optional<math::Color>& color = surfaced ? over : under;
            color = color ? Widgets::mix(*color, shown) : shown;
        }
    }

    out.box.background.color = under.value_or(math::Color::transparent());
    out.imageCover = out.image != nullptr ? over.value_or(math::Color::transparent()) : math::Color::transparent();
}

// The sides go from the top one clockwise, so the start side is the left one unless the node reads right to left. A side without a paint takes the theme color `border`, and a side painted with a gradient lays that gradient over the whole border.
void StyleResolver::writeBorder(const Context& context, const BoxStyle& box, ResolvedStyle::Part& out) {
    const bool rightToLeft = context.isRightToLeft();
    const std::array<const std::optional<BorderSide>*, 4> sides{&box.border.top, rightToLeft ? &box.border.start : &box.border.end, &box.border.bottom, rightToLeft ? &box.border.end : &box.border.start};
    graphics2d::Box2D::Border& border = out.box.border;
    border.gradient.reset();
    for (std::size_t index = 0; index < sides.size(); ++index) {
        const std::optional<BorderSide>& side = *sides[index];
        graphics2d::Box2D::Side& target = border.sides[index];
        target = {.width = 0.0F, .color = math::Color::transparent()};
        if (!side) {
            continue;
        }

        target.width = side->width;
        if (const Paint::Gradient* gradient = side->color.findGradient()) {
            border.gradient = toGradient(context, *gradient);
            continue;
        }

        const math::Color* own = side->color.findColor();
        const Theme::Color* role = side->color.findRole();
        target.color = own != nullptr ? *own : context.getColor(role != nullptr ? *role : Theme::Color::Border);
    }

    border.style = box.border.style.value_or(graphics2d::Box2D::BorderStyle::Solid);
    border.align = box.borderAlign.value_or(graphics2d::Box2D::BorderAlign::Inside);
    border.dash = box.border.dash.value_or(0.0F);
    border.gap = box.border.gap.value_or(0.0F);
}

// The elevation of the theme casts the shadow that floating surfaces cast, nearer and lighter at a lower level, under the shadows of the box. Level 2 casts the shadow of a dialog.
void StyleResolver::writeShadows(const Context& context, const BoxStyle& box, ResolvedStyle::Part& out) {
    std::vector<graphics2d::Box2D::Shadow>& shadows = out.box.shadows;
    shadows.clear();
    const std::span<const Shadow> own = box.shadows ? std::span<const Shadow>(*box.shadows) : std::span<const Shadow>();
    for (const Shadow& shadow : own) {
        shadows.push_back({.offset = {shadow.x, shadow.y}, .blur = shadow.blur, .spread = shadow.spread, .color = toColor(context, shadow.color), .inset = shadow.inset});
    }

    const float level = box.elevation.value_or(0.0F);
    if (level <= 0.0F) {
        return;
    }

    const float lift = level * 0.5F;
    const math::Color shade = context.getColor(Theme::Color::Shadow);
    const float size = context.getMetric(Theme::Metric::ShadowSize) * lift;
    shadows.push_back({.offset = {0.0F, context.getMetric(Theme::Metric::ShadowOffset) * lift}, .blur = size * 2.0F, .spread = 0.0F, .color = shade.withAlpha(std::min(1.0F, shade.a * lift)), .inset = false});
}

graphics::Gradient StyleResolver::toGradient(const Context& context, const Paint::Gradient& gradient) {
    std::vector<graphics::Gradient::Stop> stops;
    stops.reserve(gradient.stops.size());
    for (const Paint::Gradient::Stop& stop : gradient.stops) {
        stops.push_back({.offset = stop.offset, .color = toColor(context, stop.color)});
    }

    graphics::Gradient made(std::move(stops), gradient.kind);
    made.setAngle(gradient.angle);
    made.setCenter(gradient.center);
    made.setRadius(gradient.radius);
    return made;
}

// A font that names a theme font role takes the family, size and weight of that role around the node, and any other font is a family that the UI registered. Every font role of the nodes inside takes the values, as the text of nested elements does.
std::shared_ptr<const Style> StyleResolver::makeTextRoles(const Context& context, const TextStyle& text) {
    Style::Font font{.font = std::nullopt, .size = text.size, .bold = text.bold, .italic = text.italic, .ligatures = std::nullopt};
    if (text.font) {
        if (const std::optional<Theme::Font> role = Theme::fontFromName(*text.font)) {
            font.font = context.getFontName(*role);
            font.size = text.size.value_or(context.getFontSize(*role) / context.getTextScale());
            font.bold = text.bold.value_or(context.isFontBold(*role));
            font.italic = text.italic.value_or(context.isFontItalic(*role));
        } else {
            font.font = *text.font;
        }
    }

    const std::optional<math::Color> color = text.color ? std::optional(toColor(context, *text.color)) : std::nullopt;
    return std::make_shared<const Style>(Style::forText(color, font));
}

} // namespace haylen::ui
