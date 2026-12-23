#include "haylen/ui/motion/Interpolation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>

namespace haylen::ui {

math::Color Interpolation::lerpColor(math::Color from, math::Color to, float share) noexcept {
    const std::array<float, 4> first = toOklab(from);
    const std::array<float, 4> second = toOklab(to);
    std::array<float, 4> mixed{};
    for (std::size_t index = 0; index < mixed.size(); ++index) {
        mixed[index] = first[index] + (second[index] - first[index]) * share;
    }

    return fromOklab(mixed);
}

std::array<float, 4> Interpolation::toOklab(math::Color color) noexcept {
    const float red = toLinear(color.r);
    const float green = toLinear(color.g);
    const float blue = toLinear(color.b);
    const float longCone = std::cbrt(0.4122214708F * red + 0.5363325363F * green + 0.0514459929F * blue);
    const float mediumCone = std::cbrt(0.2119034982F * red + 0.6806995451F * green + 0.1073969566F * blue);
    const float shortCone = std::cbrt(0.0883024619F * red + 0.2817188376F * green + 0.6299787005F * blue);
    const float lightness = 0.2104542553F * longCone + 0.7936177850F * mediumCone - 0.0040720468F * shortCone;
    const float greenRed = 1.9779984951F * longCone - 2.4285922050F * mediumCone + 0.4505937099F * shortCone;
    const float blueYellow = 0.0259040371F * longCone + 0.7827717662F * mediumCone - 0.8086757660F * shortCone;
    return {lightness * color.a, greenRed * color.a, blueYellow * color.a, color.a};
}

// A spring that overshoots may carry a color past the colors of the screen, which shows as the nearest color the screen has.
math::Color Interpolation::fromOklab(const std::array<float, 4>& lab) noexcept {
    const float alpha = std::clamp(lab[3], 0.0F, 1.0F);
    if (alpha <= 0.0F) {
        return math::Color::transparent();
    }

    const float lightness = lab[0] / lab[3];
    const float greenRed = lab[1] / lab[3];
    const float blueYellow = lab[2] / lab[3];
    const float longCone = std::pow(lightness + 0.3963377774F * greenRed + 0.2158037573F * blueYellow, 3.0F);
    const float mediumCone = std::pow(lightness - 0.1055613458F * greenRed - 0.0638541728F * blueYellow, 3.0F);
    const float shortCone = std::pow(lightness - 0.0894841775F * greenRed - 1.2914855480F * blueYellow, 3.0F);
    const float red = 4.0767416621F * longCone - 3.3077115913F * mediumCone + 0.2309699292F * shortCone;
    const float green = -1.2684380046F * longCone + 2.6097574011F * mediumCone - 0.3413193965F * shortCone;
    const float blue = -0.0041960863F * longCone - 0.7034186147F * mediumCone + 1.7076147010F * shortCone;
    return {std::clamp(toSrgb(red), 0.0F, 1.0F), std::clamp(toSrgb(green), 0.0F, 1.0F), std::clamp(toSrgb(blue), 0.0F, 1.0F), alpha};
}

float Interpolation::toLinear(float channel) noexcept {
    return channel <= 0.04045F ? channel / 12.92F : std::pow((channel + 0.055F) / 1.055F, 2.4F);
}

float Interpolation::toSrgb(float channel) noexcept {
    const float bounded = std::max(channel, 0.0F);
    return bounded <= 0.0031308F ? bounded * 12.92F : 1.055F * std::pow(bounded, 1.0F / 2.4F) - 0.055F;
}

float Interpolation::toExponent(const graphics2d::Box2D::Corner& corner) noexcept {
    switch (corner.shape) {
    case graphics2d::Box2D::CornerShape::Round:
        return 2.0F;
    case graphics2d::Box2D::CornerShape::Cut:
        return 1.0F;
    case graphics2d::Box2D::CornerShape::Superellipse:
        return corner.exponent;
    case graphics2d::Box2D::CornerShape::Continuous:
        return kContinuousExponent;
    }

    return corner.exponent;
}

void Interpolation::align(Part& first, Part& second, Transition::Property property) {
    switch (property) {
    case Transition::Property::Background:
        alignGradients(first.box.background.gradient, first.box.background.color, second.box.background.gradient, second.box.background.color);
        break;
    case Transition::Property::Border:
        if (first.box.border.gradient && second.box.border.gradient) {
            alignGradients(first.box.border.gradient, first.box.border.sides[0].color, second.box.border.gradient, second.box.border.sides[0].color);
        }
        break;
    case Transition::Property::Radius:
        alignPolygons(first, second);
        break;
    case Transition::Property::Shadows:
        alignShadows(first.box.shadows, second.box.shadows);
        alignShadows(second.box.shadows, first.box.shadows);
        break;
    default:
        break;
    }
}

// The morph starts from what the first look shows, so a look that is on its way to another one goes on from there.
void Interpolation::alignPolygons(Part& first, Part& second) {
    const std::shared_ptr<const graphics2d::PolygonShape2D> from = first.box.polygon;
    const std::shared_ptr<const graphics2d::PolygonShape2D> to = second.box.polygon;
    first.morph.reset();
    second.morph.reset();
    if (from == nullptr || to == nullptr || from->isSameForm(*to)) {
        return;
    }

    first.morph = std::make_shared<graphics2d::PolygonShape2D>(*from, *to);
    first.morphProgress = 0.0F;
    second.morph = first.morph;
    second.morphProgress = 1.0F;
}

// A color background meets a gradient as a gradient of that one color, and two gradients meet over the offsets of the stops of both.
void Interpolation::alignGradients(std::optional<graphics::Gradient>& first, math::Color firstColor, std::optional<graphics::Gradient>& second, math::Color secondColor) {
    if (!first && !second) {
        return;
    }

    if (!first) {
        first = solid(*second, firstColor);
        return;
    }

    if (!second) {
        second = solid(*first, secondColor);
        return;
    }

    std::vector<float> offsets;
    for (const graphics::Gradient::Stop& stop : first->getStops()) {
        offsets.push_back(stop.offset);
    }

    for (const graphics::Gradient::Stop& stop : second->getStops()) {
        offsets.push_back(stop.offset);
    }

    std::ranges::sort(offsets);
    const auto repeated = std::ranges::unique(offsets);
    offsets.erase(repeated.begin(), repeated.end());
    if (offsets.size() != first->getStops().size()) {
        first = resample(*first, offsets);
    }

    if (offsets.size() != second->getStops().size()) {
        second = resample(*second, offsets);
    }
}

graphics::Gradient Interpolation::solid(const graphics::Gradient& shape, math::Color color) {
    std::vector<graphics::Gradient::Stop> stops = shape.getStops();
    for (graphics::Gradient::Stop& stop : stops) {
        stop.color = color;
    }

    return copyShape(graphics::Gradient(std::move(stops), shape.getKind()), shape);
}

graphics::Gradient Interpolation::copyShape(graphics::Gradient gradient, const graphics::Gradient& shape) {
    gradient.setAngle(shape.getAngle());
    gradient.setCenter(shape.getCenter());
    gradient.setRadius(shape.getRadius());
    gradient.setDithered(shape.isDithered());
    return gradient;
}

graphics::Gradient Interpolation::resample(const graphics::Gradient& gradient, std::span<const float> offsets) {
    std::vector<graphics::Gradient::Stop> stops;
    stops.reserve(offsets.size());
    for (const float offset : offsets) {
        stops.push_back({.offset = offset, .color = gradient.getColor(offset)});
    }

    return copyShape(graphics::Gradient(std::move(stops), gradient.getKind()), gradient);
}

// A shadow that only one list has meets a transparent copy of itself, so it grows out of nothing in place instead of out of another shadow.
void Interpolation::alignShadows(std::vector<graphics2d::Box2D::Shadow>& first, const std::vector<graphics2d::Box2D::Shadow>& second) {
    for (std::size_t index = first.size(); index < second.size(); ++index) {
        graphics2d::Box2D::Shadow padding = second[index];
        padding.color = padding.color.withAlpha(0.0F);
        first.push_back(padding);
    }
}

void Interpolation::gather(const Part& part, const Part& other, Transition::Property property, std::vector<float>& numbers) {
    switch (property) {
    case Transition::Property::Background:
    case Transition::Property::Border:
    case Transition::Property::Radius:
    case Transition::Property::Shadows:
    case Transition::Property::Outline:
        gatherBox(part, other, property, numbers);
        break;
    case Transition::Property::Color:
        if (part.textColor && other.textColor) {
            addColor(*part.textColor, numbers);
        }
        break;
    case Transition::Property::Opacity:
        numbers.push_back(part.opacity);
        break;
    case Transition::Property::Tint:
        addColor(part.tint, numbers);
        break;
    case Transition::Property::Transform:
        numbers.push_back(part.translate.x);
        numbers.push_back(part.translate.y);
        numbers.push_back(part.scale.x);
        numbers.push_back(part.scale.y);
        break;
    case Transition::Property::Padding:
    case Transition::Property::Margin:
    case Transition::Property::Width:
    case Transition::Property::Height:
        gatherLayout(part, other, property, numbers);
        break;
    }
}

void Interpolation::gatherBox(const Part& part, const Part& other, Transition::Property property, std::vector<float>& numbers) {
    const graphics2d::Box2D& box = part.box;
    const graphics2d::Box2D& otherBox = other.box;
    switch (property) {
    case Transition::Property::Background:
        addColor(box.background.color, numbers);
        if (box.background.gradient && otherBox.background.gradient && box.background.gradient->getStops().size() == otherBox.background.gradient->getStops().size()) {
            addGradient(*box.background.gradient, numbers);
        }
        break;
    case Transition::Property::Border:
        for (const graphics2d::Box2D::Side& side : box.border.sides) {
            numbers.push_back(side.width);
            addColor(side.color, numbers);
        }

        if (box.border.gradient && otherBox.border.gradient && box.border.gradient->getStops().size() == otherBox.border.gradient->getStops().size()) {
            addGradient(*box.border.gradient, numbers);
        }

        numbers.push_back(box.border.dash);
        numbers.push_back(box.border.gap);
        break;
    case Transition::Property::Radius: {
        const std::array<Corners::Corner, 4> corners{part.radius.topStart, part.radius.topEnd, part.radius.bottomEnd, part.radius.bottomStart};
        const std::array<Corners::Corner, 4> otherCorners{other.radius.topStart, other.radius.topEnd, other.radius.bottomEnd, other.radius.bottomStart};
        for (std::size_t index = 0; index < corners.size(); ++index) {
            if (corners[index].percent == otherCorners[index].percent) {
                numbers.push_back(corners[index].x);
                numbers.push_back(corners[index].y);
            }

            numbers.push_back(toExponent(box.corners[index]));
        }

        if (part.morph != nullptr) {
            numbers.push_back(part.morphProgress);
        }
        break;
    }
    case Transition::Property::Shadows:
        for (std::size_t index = 0; index < std::min(box.shadows.size(), otherBox.shadows.size()); ++index) {
            const graphics2d::Box2D::Shadow& shadow = box.shadows[index];
            numbers.push_back(shadow.offset.x);
            numbers.push_back(shadow.offset.y);
            numbers.push_back(shadow.blur);
            numbers.push_back(shadow.spread);
            addColor(shadow.color, numbers);
        }
        break;
    case Transition::Property::Outline:
        numbers.push_back(box.outline.width);
        addColor(box.outline.color, numbers);
        numbers.push_back(box.outline.offset);
        numbers.push_back(box.outline.dash);
        numbers.push_back(box.outline.gap);
        break;
    default:
        break;
    }
}

// A padding that a part leaves out is no padding, while a margin or a size that only one part names, or a limit without a bound, switches halfway.
void Interpolation::gatherLayout(const Part& part, const Part& other, Transition::Property property, std::vector<float>& numbers) {
    switch (property) {
    case Transition::Property::Padding:
        addInsets(part.padding.value_or(math::Insets{}), numbers);
        break;
    case Transition::Property::Margin:
        if (part.margin && other.margin) {
            addInsets(*part.margin, numbers);
        }
        break;
    case Transition::Property::Width:
        addLength(part.width, other.width, numbers);
        addLength(part.minWidth, other.minWidth, numbers);
        addLength(part.maxWidth, other.maxWidth, numbers);
        break;
    case Transition::Property::Height:
        addLength(part.height, other.height, numbers);
        addLength(part.minHeight, other.minHeight, numbers);
        addLength(part.maxHeight, other.maxHeight, numbers);
        break;
    default:
        break;
    }
}

void Interpolation::scatter(std::span<const float> numbers, const Part& from, const Part& to, bool switched, Transition::Property property, Part& out) {
    Reader reader(numbers);
    switch (property) {
    case Transition::Property::Background:
    case Transition::Property::Border:
    case Transition::Property::Radius:
    case Transition::Property::Shadows:
    case Transition::Property::Outline:
        scatterBox(reader, from, to, switched, property, out);
        break;
    case Transition::Property::Color:
        out.textColor = from.textColor && to.textColor ? std::optional<math::Color>(reader.takeColor()) : (switched ? to.textColor : from.textColor);
        break;
    case Transition::Property::Opacity:
        out.opacity = std::clamp(reader.take(), 0.0F, 1.0F);
        break;
    case Transition::Property::Tint:
        out.tint = reader.takeColor();
        break;
    case Transition::Property::Transform:
        out.translate = reader.takeVec2();
        out.scale = reader.takeVec2();
        break;
    case Transition::Property::Padding:
    case Transition::Property::Margin:
    case Transition::Property::Width:
    case Transition::Property::Height:
        scatterLayout(reader, from, to, switched, property, out);
        break;
    }
}

// Corners whose shapes differ pass through superellipses, and the exact shape of the target returns once the motion ends.
void Interpolation::scatterBox(Reader& reader, const Part& from, const Part& to, bool switched, Transition::Property property, Part& out) {
    const Part& discrete = switched ? to : from;
    graphics2d::Box2D& box = out.box;
    switch (property) {
    case Transition::Property::Background: {
        box.background.color = reader.takeColor();
        const std::optional<graphics::Gradient>& first = from.box.background.gradient;
        const std::optional<graphics::Gradient>& second = to.box.background.gradient;
        const bool moving = first && second && first->getStops().size() == second->getStops().size();
        box.background.gradient = moving ? std::optional<graphics::Gradient>(readGradient(reader, *discrete.box.background.gradient)) : discrete.box.background.gradient;
        out.image = discrete.image;
        break;
    }
    case Transition::Property::Border: {
        for (graphics2d::Box2D::Side& side : box.border.sides) {
            side.width = std::max(reader.take(), 0.0F);
            side.color = reader.takeColor();
        }

        const std::optional<graphics::Gradient>& first = from.box.border.gradient;
        const std::optional<graphics::Gradient>& second = to.box.border.gradient;
        const bool moving = first && second && first->getStops().size() == second->getStops().size();
        box.border.gradient = moving ? std::optional<graphics::Gradient>(readGradient(reader, *discrete.box.border.gradient)) : discrete.box.border.gradient;
        box.border.dash = std::max(reader.take(), 0.0F);
        box.border.gap = std::max(reader.take(), 0.0F);
        box.border.style = discrete.box.border.style;
        box.border.align = discrete.box.border.align;
        break;
    }
    case Transition::Property::Radius: {
        const std::array<Corners::Corner Corners::*, 4> members{&Corners::topStart, &Corners::topEnd, &Corners::bottomEnd, &Corners::bottomStart};
        for (std::size_t index = 0; index < members.size(); ++index) {
            const Corners::Corner& first = from.radius.*members[index];
            const Corners::Corner& second = to.radius.*members[index];
            Corners::Corner& corner = out.radius.*members[index];
            if (first.percent == second.percent) {
                corner = {.x = std::max(reader.take(), 0.0F), .y = std::max(reader.take(), 0.0F), .percent = second.percent};
            } else {
                corner = discrete.radius.*members[index];
            }

            const float exponent = reader.take();
            const graphics2d::Box2D::Corner& target = to.box.corners[index];
            if (from.box.corners[index].shape == target.shape && target.shape != graphics2d::Box2D::CornerShape::Superellipse) {
                box.corners[index].shape = target.shape;
                continue;
            }

            box.corners[index].shape = graphics2d::Box2D::CornerShape::Superellipse;
            box.corners[index].exponent = std::clamp(exponent, graphics2d::Box2D::kMinExponent, graphics2d::Box2D::kMaxExponent);
        }

        // A box that takes a polygon in place of its corners, or gives one up, switches halfway.
        box.polygon = discrete.box.polygon;
        if (from.morph != nullptr) {
            from.morph->setProgress(reader.take());
            box.polygon = from.morph;
        }
        break;
    }
    case Transition::Property::Shadows: {
        const std::size_t count = std::min(from.box.shadows.size(), to.box.shadows.size());
        box.shadows.resize(count);
        for (std::size_t index = 0; index < count; ++index) {
            graphics2d::Box2D::Shadow& shadow = box.shadows[index];
            shadow.offset = reader.takeVec2();
            shadow.blur = std::max(reader.take(), 0.0F);
            shadow.spread = reader.take();
            shadow.color = reader.takeColor();
            shadow.inset = discrete.box.shadows[index].inset;
        }
        break;
    }
    case Transition::Property::Outline:
        box.outline.width = std::max(reader.take(), 0.0F);
        box.outline.color = reader.takeColor();
        box.outline.offset = reader.take();
        box.outline.dash = std::max(reader.take(), 0.0F);
        box.outline.gap = std::max(reader.take(), 0.0F);
        box.outline.style = discrete.box.outline.style;
        break;
    default:
        break;
    }
}

void Interpolation::scatterLayout(Reader& reader, const Part& from, const Part& to, bool switched, Transition::Property property, Part& out) {
    switch (property) {
    case Transition::Property::Padding:
        out.padding = reader.takeInsets();
        break;
    case Transition::Property::Margin:
        out.margin = from.margin && to.margin ? std::optional<math::Insets>(reader.takeInsets()) : (switched ? to.margin : from.margin);
        break;
    case Transition::Property::Width:
        readLength(reader, from.width, to.width, switched, out.width);
        readLength(reader, from.minWidth, to.minWidth, switched, out.minWidth);
        readLength(reader, from.maxWidth, to.maxWidth, switched, out.maxWidth);
        break;
    case Transition::Property::Height:
        readLength(reader, from.height, to.height, switched, out.height);
        readLength(reader, from.minHeight, to.minHeight, switched, out.minHeight);
        readLength(reader, from.maxHeight, to.maxHeight, switched, out.maxHeight);
        break;
    default:
        break;
    }
}

void Interpolation::gatherStyleProperty(const StyleProperty::Resolved& value, bool color, std::vector<float>& numbers) {
    if (color) {
        addColor(value.color, numbers);
    } else {
        numbers.push_back(value.number);
    }
}

void Interpolation::scatterStyleProperty(std::span<const float> numbers, bool color, StyleProperty::Resolved& out) {
    Reader reader(numbers);
    if (color) {
        out.color = reader.takeColor();
    } else {
        out.number = reader.take();
    }
}

void Interpolation::addColor(math::Color color, std::vector<float>& numbers) {
    const std::array<float, 4> lab = toOklab(color);
    numbers.insert(numbers.end(), lab.begin(), lab.end());
}

void Interpolation::addInsets(const math::Insets& insets, std::vector<float>& numbers) {
    numbers.push_back(insets.left);
    numbers.push_back(insets.top);
    numbers.push_back(insets.right);
    numbers.push_back(insets.bottom);
}

void Interpolation::addGradient(const graphics::Gradient& gradient, std::vector<float>& numbers) {
    for (const graphics::Gradient::Stop& stop : gradient.getStops()) {
        numbers.push_back(stop.offset);
        addColor(stop.color, numbers);
    }

    numbers.push_back(gradient.getAngle());
}

// The stops of a gradient that moves keep their order, since both ends hold them in order and every stop moves by its own share.
graphics::Gradient Interpolation::readGradient(Reader& reader, const graphics::Gradient& shape) {
    std::vector<graphics::Gradient::Stop> stops(shape.getStops().size());
    float floor = 0.0F;
    for (graphics::Gradient::Stop& stop : stops) {
        stop.offset = std::clamp(reader.take(), floor, 1.0F);
        stop.color = reader.takeColor();
        floor = stop.offset;
    }

    graphics::Gradient gradient = copyShape(graphics::Gradient(std::move(stops), shape.getKind()), shape);
    gradient.setAngle(reader.take());
    return gradient;
}

void Interpolation::addLength(const std::optional<float>& length, const std::optional<float>& other, std::vector<float>& numbers) {
    if (isLength(length) && isLength(other)) {
        numbers.push_back(*length);
    }
}

void Interpolation::readLength(Reader& reader, const std::optional<float>& from, const std::optional<float>& to, bool switched, std::optional<float>& out) noexcept {
    if (isLength(from) && isLength(to)) {
        out = std::max(reader.take(), 0.0F);
        return;
    }

    out = switched ? to : from;
}

bool Interpolation::isLength(const std::optional<float>& length) noexcept {
    return length.has_value() && std::isfinite(*length);
}

float Interpolation::Reader::take() noexcept {
    return numbers[place++];
}

math::Vec2 Interpolation::Reader::takeVec2() noexcept {
    const float x = take();
    const float y = take();
    return {x, y};
}

math::Color Interpolation::Reader::takeColor() noexcept {
    std::array<float, 4> lab{};
    for (float& channel : lab) {
        channel = take();
    }

    return fromOklab(lab);
}

math::Insets Interpolation::Reader::takeInsets() noexcept {
    const float left = take();
    const float top = take();
    const float right = take();
    const float bottom = take();
    return {.left = left, .top = top, .right = right, .bottom = bottom};
}

} // namespace haylen::ui
