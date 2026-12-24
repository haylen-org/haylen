#include "ui/style/StyleResolver.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "ui/Widgets.hpp"

namespace haylen::ui {

StyleKey StyleResolver::Layers::getKeys() const noexcept {
    StyleKey keys;
    visit([&keys](const ComponentStyle& style) { keys |= style.getKeys(); });
    return keys;
}

bool StyleResolver::Layers::hasEdge(PartStyle::Edge edge) const noexcept {
    bool found = false;
    // clang-format off
    visit([&found, edge](const ComponentStyle& style) {
        found = found || style.getNode().findEdge(edge) != nullptr;
        for (const ComponentStyle::Part& part : style.getParts()) {
            found = found || part.second.findEdge(edge) != nullptr;
        }
    });
    // clang-format on
    return found;
}

std::uint8_t StyleResolver::Layers::getReach(StyleKey from, StyleKey to) const noexcept {
    std::uint8_t reach = 0;
    visit([&](const ComponentStyle& style) { reach |= style.getReach(from, to); });
    return reach;
}

// The node resolves first, so each part that sets no text color of its own takes that of the node, and the text values of the node become the theme roles of the nodes inside it. A part without a transition of its own moves as the node does.
void StyleResolver::resolve(Context& context, const Layers& layers, std::span<const std::string> parts, StyleKey key, ResolvedStyle& out, std::optional<PartStyle::Edge> edge) {
    std::vector<ResolvedStyle::Part>& resolved = out.getParts();
    resolved.resize(parts.size() + 1);
    out.clearTransitions();

    StyleBlock values;
    layers.visit([&](const ComponentStyle& style) { style.getNode().applyTo(values, key); });
    layers.visit([&](const ComponentStyle& style) { applyEdge(&style.getNode(), edge, values); });
    values.box.resolveTokens(context);
    flatten(context, values, resolved.front());
    const std::span<const StyleProperty> declared = layers.getKind().getStyleProperties();
    writeProperties(context, values, declared, resolved.front());
    writeTransitions(context, values.motion, nullptr, declared, resolved.front(), out);
    out.setTextRoles(values.text.isEmpty() ? nullptr : makeTextRoles(context, values.text));

    for (std::size_t index = 0; index < parts.size(); ++index) {
        StyleBlock partValues;
        const std::string_view name = parts[index];
        layers.visit([&](const ComponentStyle& style) { applyPart(style, name, key, partValues); });
        layers.visit([&](const ComponentStyle& style) { applyEdge(style.findPart(name), edge, partValues); });
        partValues.box.resolveTokens(context);
        ResolvedStyle::Part& part = resolved[index + 1];
        flatten(context, partValues, part);
        writeProperties(context, partValues, declared, part);
        writeTransitions(context, partValues.motion, &values.motion, declared, part, out);
        if (!part.textColor) {
            part.textColor = resolved.front().textColor;
        }
    }
}

void StyleResolver::applyEdge(const PartStyle* style, std::optional<PartStyle::Edge> edge, StyleBlock& values) {
    if (style == nullptr || !edge) {
        return;
    }

    if (const StyleBlock* found = style->findEdge(*edge)) {
        values.apply(*found);
    }
}

// The tokens of a transition take their values from the theme around the node, and a transition that changes the values at once leaves the property without one. A style property of the kind takes the transition that names it or the one of every value, as the other values do.
void StyleResolver::writeTransitions(const Context& context, const MotionStyle& motion, const MotionStyle* node, std::span<const StyleProperty> declared, ResolvedStyle::Part& part, ResolvedStyle& out) {
    part.transitions.fill(0);
    for (std::size_t index = 0; index < Transition::kPropertyCount; ++index) {
        const auto property = static_cast<Transition::Property>(index);
        const std::optional<Transition>& own = motion.find(property);
        const std::optional<Transition>& chosen = own.has_value() || node == nullptr ? own : node->find(property);
        if (!chosen) {
            continue;
        }

        Transition resolved = *chosen;
        resolved.resolveTokens(context.getTheme());
        if (!resolved.isInstant()) {
            out.setTransition(part, property, resolved);
        }
    }

    part.propertyTransitions.assign(declared.size(), 0);
    for (std::size_t index = 0; index < declared.size(); ++index) {
        const Transition* own = motion.findStyleProperty(declared[index].name);
        const Transition* chosen = own != nullptr || node == nullptr ? own : node->findStyleProperty(declared[index].name);
        if (chosen == nullptr) {
            continue;
        }

        Transition resolved = *chosen;
        resolved.resolveTokens(context.getTheme());
        if (!resolved.isInstant()) {
            out.setPropertyTransition(part, index, resolved);
        }
    }
}

void StyleResolver::applyPart(const ComponentStyle& style, std::string_view part, StyleKey key, StyleBlock& values) {
    if (const PartStyle* found = style.findPart(part)) {
        found->applyTo(values, key);
    }
}

math::Color StyleResolver::toColor(const Context& context, const Style::Color& color) {
    if (const auto* own = std::get_if<math::Color>(&color)) {
        return *own;
    }

    if (const auto* named = std::get_if<Theme::PaletteColor>(&color)) {
        return context.getPaletteColor(named->name);
    }

    return context.getColor(std::get<Theme::Color>(color));
}

// A paint that names no color takes the color of the fallback role.
math::Color StyleResolver::toColor(const Context& context, const Paint& paint, Theme::Color fallback) {
    if (const math::Color* own = paint.findColor()) {
        return *own;
    }

    if (const Theme::PaletteColor* named = paint.findPaletteColor()) {
        return context.getPaletteColor(named->name);
    }

    const Theme::Color* role = paint.findRole();
    return context.getColor(role != nullptr ? *role : fallback);
}

void StyleResolver::flatten(Context& context, const StyleBlock& values, ResolvedStyle::Part& out) {
    const BoxStyle& box = values.box;
    const bool rightToLeft = context.isRightToLeft();
    const float level = box.elevation.value_or(0.0F);
    const std::optional<Theme::Elevation> elevation = level > 0.0F ? std::optional(context.getElevation(level)) : std::nullopt;
    writeBackground(context, box, elevation ? elevation->tint : 0.0F, out);
    writeBorder(context, box, out);
    writeShadows(context, box, elevation, out);

    out.radius = box.radius.value_or(Corners{});
    for (graphics2d::Box2D::Corner& corner : out.box.corners) {
        corner.shape = box.cornerShape.value_or(graphics2d::Box2D::CornerShape::Round);
        corner.exponent = box.cornerExponent.value_or(graphics2d::Box2D::kDefaultExponent);
    }

    out.box.polygon = box.polygon ? box.polygon->getShape() : nullptr;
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
    out.translate = values.effects.translate.value_or(math::Vec2{});
    out.scale = values.effects.scale.value_or(math::Vec2{1.0F, 1.0F});
    writeEffects(context, values.effects, out);
}

// Each property takes the value that the layers set last for it, or its initial value, and a color takes a theme color role from the layers around the node. A class styles every kind that holds it, so a value of a class whose type differs from the property of the same name of the kind sets nothing, as a part of a class that the kind lacks styles nothing.
void StyleResolver::writeProperties(const Context& context, const StyleBlock& values, std::span<const StyleProperty> declared, ResolvedStyle::Part& out) {
    out.properties.resize(declared.size());
    for (std::size_t index = 0; index < declared.size(); ++index) {
        const StyleProperty& property = declared[index];
        const auto found = std::ranges::find(values.properties, property.name, &StyleBlock::PropertyValue::first);
        const bool set = found != values.properties.end() && std::holds_alternative<Style::Color>(found->second) == property.isColor();
        const StyleProperty::Value& value = set ? found->second : property.initial;
        StyleProperty::Resolved& resolved = out.properties[index];
        if (const auto* color = std::get_if<Style::Color>(&value)) {
            resolved.color = toColor(context, *color);
        } else {
            resolved.number = std::get<float>(value);
        }
    }
}

// The functions of a filter fold in their order with the colors of their drop shadows, and a backdrop of filter functions is a glass that shows what lies behind through them alone.
void StyleResolver::writeEffects(const Context& context, const Effects& effects, ResolvedStyle::Part& out) {
    out.filter = {};
    out.filterBlurImage.clear();
    for (const Effects::FilterFunction& entry : effects.filter ? std::span<const Effects::FilterFunction>(*effects.filter) : std::span<const Effects::FilterFunction>()) {
        graphics2d::Filter2D::Function function = entry.function;
        if (entry.shadowColor) {
            function.shadow.color = toColor(context, *entry.shadowColor);
        }

        out.filter.add(function);
        if (function.map) {
            out.filterBlurImage = entry.blurImage;
        }
    }

    out.blendMode = effects.blendMode.value_or(graphics::BlendMode::Type::Alpha);
    out.clip = effects.clip.value_or(Effects::Clip::None);
    out.mask.reset();
    if (effects.mask) {
        ResolvedStyle::Mask mask;
        mask.mode = effects.mask->mode;
        mask.image = effects.mask->image;
        if (effects.mask->gradient) {
            mask.gradient = toGradient(context, *effects.mask->gradient);
        }

        out.mask = std::move(mask);
    }

    out.backdrop.reset();
    out.backdropBlurImage.clear();
    if (!effects.backdrop) {
        return;
    }

    const Effects::Backdrop& backdrop = *effects.backdrop;
    if (backdrop.glass) {
        graphics2d::Glass2D& glass = out.backdrop.emplace(*backdrop.glass);
        glass.tint = backdrop.tint ? toColor(context, *backdrop.tint) : glass.tint;
        out.backdropBlurImage = backdrop.blurImage;
        return;
    }

    graphics2d::Filter2D filter;
    for (const Effects::FilterFunction& entry : backdrop.filter) {
        filter.add(entry.function);
        if (entry.function.map) {
            out.backdropBlurImage = entry.blurImage;
        }
    }

    out.backdrop = graphics2d::Glass2D{.blur = filter.blur, .blurMap = filter.blurMap, .colors = filter.colors};
}

// The color layers blend from the bottom one up, each over the color below it by its alpha, the first one as it is, and the first surface layer splits them. The image of a theme surface frames the box when the theme has one, the top one that it has, the colors under the surface layers fill the box or tint that image, and the colors over them paint over the image and paint nothing without one. The tint of the elevation lays the color `surfaceTint` over the colors under the surface layers by its share, and a gradient layer paints over the color of the box.
void StyleResolver::writeBackground(Context& context, const BoxStyle& box, float tint, ResolvedStyle::Part& out) {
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
            const math::Color shown = toColor(context, layer, Theme::Color::Background);
            std::optional<math::Color>& color = surfaced ? over : under;
            color = color ? Widgets::mix(*color, shown) : shown;
        }
    }

    if (under && tint > 0.0F) {
        const math::Color surfaceTint = context.getColor(Theme::Color::SurfaceTint);
        under = Widgets::mix(*under, surfaceTint.withAlpha(surfaceTint.a * tint)).withAlpha(under->a);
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

        target.color = toColor(context, side->color, Theme::Color::Border);
    }

    border.style = box.border.style.value_or(graphics2d::Box2D::BorderStyle::Solid);
    border.align = box.borderAlign.value_or(graphics2d::Box2D::BorderAlign::Inside);
    border.dash = box.border.dash.value_or(0.0F);
    border.gap = box.border.gap.value_or(0.0F);
}

// The elevation of the theme casts its key and ambient shadows under the shadows of the box, each in its color role by its opacity, and a shadow without opacity casts nothing.
void StyleResolver::writeShadows(const Context& context, const BoxStyle& box, const std::optional<Theme::Elevation>& elevation, ResolvedStyle::Part& out) {
    std::vector<graphics2d::Box2D::Shadow>& shadows = out.box.shadows;
    shadows.clear();
    const std::span<const Shadow> own = box.shadows ? std::span<const Shadow>(*box.shadows) : std::span<const Shadow>();
    for (const Shadow& shadow : own) {
        shadows.push_back({.offset = {shadow.x, shadow.y}, .blur = shadow.blur, .spread = shadow.spread, .color = toColor(context, shadow.color), .inset = shadow.inset});
    }

    if (!elevation) {
        return;
    }

    for (const Theme::Cast* cast : {&elevation->ambient, &elevation->key}) {
        if (cast->opacity <= 0.0F) {
            continue;
        }

        const math::Color shade = context.getColor(cast->color);
        shadows.push_back({.offset = {cast->x, cast->y}, .blur = cast->blur, .spread = cast->spread, .color = shade.withAlpha(std::min(1.0F, shade.a * cast->opacity)), .inset = false});
    }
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

// A font that names a theme font role takes the family, size and weight of that role around the node, a font that names a step of the type scale, such as `type.bodyLarge`, takes the font, size, weight and slant of that step, and any other font is a family that the UI registered. Every font role of the nodes inside takes the values, as the text of nested elements does.
std::shared_ptr<const Style> StyleResolver::makeTextRoles(const Context& context, const TextStyle& text) {
    Style::Font font{.font = std::nullopt, .size = text.size, .bold = text.bold, .italic = text.italic, .ligatures = std::nullopt};
    if (text.font) {
        const std::string_view name = *text.font;
        const std::optional<Theme::TypeRole> step = name.starts_with(Theme::kTypePrefix) ? core::EnumNames<Theme::TypeRole>::fromName(name.substr(Theme::kTypePrefix.size())) : std::nullopt;
        if (const std::optional<Theme::Font> role = core::EnumNames<Theme::Font>::fromName(name)) {
            font.font = context.getFontName(*role);
            font.size = text.size.value_or(context.getBaseFontSize(*role));
            font.bold = text.bold.value_or(context.isFontBold(*role));
            font.italic = text.italic.value_or(context.isFontItalic(*role));
        } else if (step) {
            const Theme::TypeStyle& type = context.getType(*step);
            font.font = type.font;
            font.size = text.size.value_or(type.size);
            font.bold = text.bold.value_or(type.isBold());
            font.italic = text.italic.value_or(type.italic);
        } else {
            font.font = *text.font;
        }
    }

    const std::optional<math::Color> color = text.color ? std::optional(toColor(context, *text.color)) : std::nullopt;
    return std::make_shared<const Style>(Style::forText(color, font));
}

} // namespace haylen::ui
