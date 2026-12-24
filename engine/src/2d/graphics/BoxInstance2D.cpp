#include "2d/graphics/BoxInstance2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "math/HalfFloat.hpp"

namespace haylen::graphics2d {

// A length of the box is a finite number of zero or more, and an offset any finite number.
void BoxInstance2D::check(const Box2D& box) {
    const auto length = [](float value) { return value >= 0.0F && std::isfinite(value); };
    for (const Box2D::Corner& corner : box.corners) {
        if (!length(corner.radius.x) || !length(corner.radius.y)) {
            throw std::invalid_argument("A box needs corner radii of zero or more.");
        }

        if (corner.shape == Box2D::CornerShape::Superellipse && !(corner.exponent >= Box2D::kMinExponent && corner.exponent <= Box2D::kMaxExponent)) {
            throw std::invalid_argument(std::format("A superellipse corner of a box needs an exponent from {} to {}.", Box2D::kMinExponent, Box2D::kMaxExponent));
        }
    }

    const Box2D::Border& border = box.border;
    const bool sides = std::ranges::all_of(border.sides, [&length](const Box2D::Side& side) { return length(side.width); });
    if (!sides || !length(border.dash) || !length(border.gap)) {
        throw std::invalid_argument("A box needs border widths, a dash and a gap of zero or more.");
    }

    for (const Box2D::Shadow& shadow : box.shadows) {
        if (!length(shadow.blur) || !std::isfinite(shadow.spread) || !std::isfinite(shadow.offset.x) || !std::isfinite(shadow.offset.y)) {
            throw std::invalid_argument("A shadow of a box needs a blur of zero or more and a finite offset and spread.");
        }
    }

    const Box2D::Outline& outline = box.outline;
    if (!length(outline.width) || !length(outline.dash) || !length(outline.gap) || !std::isfinite(outline.offset)) {
        throw std::invalid_argument("The outline of a box needs a width, a dash and a gap of zero or more and a finite offset.");
    }
}

std::uint16_t BoxInstance2D::unorm16(float value) noexcept {
    return static_cast<std::uint16_t>(std::clamp(value, 0.0F, 1.0F) * 65535.0F + 0.5F);
}

float BoxInstance2D::exponentOf(const Box2D::Corner& corner) noexcept {
    switch (corner.shape) {
    case Box2D::CornerShape::Round:
        return 2.0F;
    case Box2D::CornerShape::Cut:
        return 1.0F;
    case Box2D::CornerShape::Superellipse:
        return corner.exponent;
    case Box2D::CornerShape::Continuous:
        break;
    }

    return kContinuousExponent;
}

// A corner without a radius on one axis is sharp on both, and every radius shrinks by the share that fits the most crowded side, so the corners keep their proportions.
void BoxInstance2D::fitRadii(const math::Rect2D& frame, std::array<math::Vec2, 4>& radii) noexcept {
    for (math::Vec2& radius : radii) {
        if (!(radius.x > 0.0F && radius.y > 0.0F)) {
            radius = {};
        }
    }

    const std::array<std::pair<float, float>, 4> sides{{
        {frame.width, radii[0].x + radii[1].x},
        {frame.width, radii[3].x + radii[2].x},
        {frame.height, radii[0].y + radii[3].y},
        {frame.height, radii[1].y + radii[2].y},
    }};
    float scale = 1.0F;
    for (const auto& [length, taken] : sides) {
        if (taken > length) {
            scale = std::min(scale, length / taken);
        }
    }

    for (math::Vec2& radius : radii) {
        radius = radius * scale;
    }
}

// The border lies inside the rectangle, half outside it or wholly outside it, and the rectangle grows by as much on each side, with the radii of its round corners, so the curve of the border keeps its center.
BoxInstance2D::Part BoxInstance2D::layOut(const math::Rect2D& rect, const Box2D& box) {
    const Box2D::Border& border = box.border;
    const float share = border.align == Box2D::BorderAlign::Inside ? 0.0F : (border.align == Box2D::BorderAlign::Center ? 0.5F : 1.0F);
    const float top = border.sides[0].width * share;
    const float right = border.sides[1].width * share;
    const float bottom = border.sides[2].width * share;
    const float left = border.sides[3].width * share;

    Part part;
    part.frame = {rect.x - left, rect.y - top, rect.width + left + right, rect.height + top + bottom};
    const std::array<math::Vec2, 4> growth{math::Vec2{left, top}, math::Vec2{right, top}, math::Vec2{right, bottom}, math::Vec2{left, bottom}};
    for (std::size_t corner = 0; corner < part.radii.size(); ++corner) {
        const Box2D::Corner& given = box.corners[corner];
        const math::Vec2 radius = given.shape == Box2D::CornerShape::Continuous ? given.radius * kContinuousExtent : given.radius;
        part.radii[corner] = radius.x > 0.0F && radius.y > 0.0F ? radius + growth[corner] : math::Vec2{};
        part.exponents[corner] = exponentOf(given);
    }

    fitRadii(part.frame, part.radii);

    for (std::size_t side = 0; side < border.sides.size(); ++side) {
        part.widths[side] = border.sides[side].width;
        part.colors[side] = border.sides[side].color;
    }

    part.fill = box.background.color;
    part.fillGradient = box.background.gradient ? &*box.background.gradient : nullptr;
    part.borderGradient = border.gradient ? &*border.gradient : nullptr;
    part.area = rect;
    part.style = border.style;

    const float widest = std::ranges::max(part.widths);
    part.dash = border.dash > 0.0F ? border.dash : 3.0F * widest;
    part.gap = border.gap > 0.0F ? border.gap : (border.style == Box2D::BorderStyle::Dotted ? widest : 2.0F * widest);
    return part;
}

// The outline grows the box by its offset and its width, and its round corners by as much, so it runs parallel to the edge of the box.
std::optional<BoxInstance2D::Part> BoxInstance2D::layOutOutline(const Part& body, const Box2D::Outline& outline) {
    if (!(outline.width > 0.0F)) {
        return std::nullopt;
    }

    const float reach = outline.offset + outline.width;
    Part part;
    part.frame = {body.frame.x - reach, body.frame.y - reach, body.frame.width + 2.0F * reach, body.frame.height + 2.0F * reach};
    if (part.frame.isEmpty()) {
        return std::nullopt;
    }

    for (std::size_t corner = 0; corner < part.radii.size(); ++corner) {
        const math::Vec2 radius = body.radii[corner];
        part.radii[corner] = radius.x > 0.0F && radius.y > 0.0F ? math::Vec2::max(radius + math::Vec2{reach, reach}, {}) : math::Vec2{};
    }

    fitRadii(part.frame, part.radii);
    part.exponents = body.exponents;
    part.widths.fill(outline.width);
    part.colors.fill(outline.color);
    part.area = part.frame;
    part.style = outline.style;
    part.dash = outline.dash > 0.0F ? outline.dash : 3.0F * outline.width;
    part.gap = outline.gap > 0.0F ? outline.gap : (outline.style == Box2D::BorderStyle::Dotted ? outline.width : 2.0F * outline.width);
    return part;
}

BoxInstance2D::Part BoxInstance2D::getPadding(const Part& body) {
    const float top = body.widths[0];
    const float right = body.widths[1];
    const float bottom = body.widths[2];
    const float left = body.widths[3];

    Part padding;
    padding.frame = {body.frame.x + left, body.frame.y + top, body.frame.width - left - right, body.frame.height - top - bottom};
    const std::array<math::Vec2, 4> inset{math::Vec2{left, top}, math::Vec2{right, top}, math::Vec2{right, bottom}, math::Vec2{left, bottom}};
    for (std::size_t corner = 0; corner < padding.radii.size(); ++corner) {
        padding.radii[corner] = math::Vec2::max(body.radii[corner] - inset[corner], {});
    }

    fitRadii(padding.frame, padding.radii);
    padding.exponents = body.exponents;
    padding.area = body.area;
    return padding;
}

bool BoxInstance2D::isVisible(const Part& part) noexcept {
    if (part.fill.a > 0.0F || part.fillGradient != nullptr) {
        return true;
    }

    for (std::size_t side = 0; side < part.widths.size(); ++side) {
        if (part.widths[side] > 0.0F && (part.borderGradient != nullptr || part.colors[side].a > 0.0F)) {
            return true;
        }
    }

    return false;
}

// A corner that is not round takes the shape variant, colors that differ between the sides that show take the sides variant unless a gradient paints the border, a border that is not solid takes the dashed one, and a gradient takes the gradient one.
std::uint8_t BoxInstance2D::getFeatures(const Part& part) noexcept {
    unsigned features = 0;
    for (std::size_t corner = 0; corner < part.radii.size(); ++corner) {
        if (part.radii[corner].x > 0.0F && part.exponents[corner] != 2.0F) {
            features |= kShapeFeature;
        }
    }

    const float widest = std::ranges::max(part.widths);
    std::optional<math::Color> shown;
    for (std::size_t side = 0; side < part.widths.size(); ++side) {
        if (part.widths[side] <= 0.0F || part.borderGradient != nullptr) {
            continue;
        }

        if (shown && *shown != part.colors[side]) {
            features |= kSidesFeature;
        }

        shown = part.colors[side];
    }

    if (widest > 0.0F && part.style != Box2D::BorderStyle::Solid) {
        features |= kDashedFeature;
    }

    if (part.fillGradient != nullptr || (widest > 0.0F && part.borderGradient != nullptr)) {
        features |= kGradientFeature;
    }

    return static_cast<std::uint8_t>(features);
}

std::optional<Shape2D> BoxInstance2D::asShape(const Part& part) noexcept {
    if (getFeatures(part) != 0) {
        return std::nullopt;
    }

    const float shorter = std::min(part.frame.width, part.frame.height) * 0.5F;
    const float width = part.widths[0];
    const bool even = std::ranges::all_of(part.widths, [width](float side) { return side == width; });
    if (!even || width > shorter) {
        return std::nullopt;
    }

    Shape2D shape{.bounds = part.frame, .color = part.fill, .borderWidth = width, .borderColor = width > 0.0F ? part.colors[0] : math::Color::transparent()};
    for (std::size_t corner = 0; corner < part.radii.size(); ++corner) {
        const math::Vec2 radius = part.radii[corner];
        if (radius.x != radius.y || radius.x > shorter) {
            return std::nullopt;
        }

        shape.radii[corner] = radius.x;
    }

    return shape;
}

float BoxInstance2D::kindOf(const graphics::Gradient* gradient) noexcept {
    if (gradient == nullptr) {
        return 0.0F;
    }

    const float dithered = gradient->isDithered() ? 4.0F : 0.0F;
    switch (gradient->getKind()) {
    case graphics::Gradient::Kind::Linear:
        return 1.0F + dithered;
    case graphics::Gradient::Kind::Radial:
        return 2.0F + dithered;
    case graphics::Gradient::Kind::Conic:
        break;
    }

    return 3.0F + dithered;
}

// A linear gradient runs from 0 to 1 between the two corners of the area furthest along its direction, a radial one reaches 1 at its radius and a conic one goes once around its center, as `graphics::Gradient` paints them, measured from the center of the box.
std::array<float, 4> BoxInstance2D::placeGradient(const graphics::Gradient& gradient, const math::Rect2D& area, math::Vec2 center) noexcept {
    const math::Vec2 size = area.getSize();
    const math::Vec2 middle = area.getMin() + gradient.getCenter() * size - center;
    switch (gradient.getKind()) {
    case graphics::Gradient::Kind::Linear: {
        const math::Vec2 direction{std::cos(gradient.getAngle()), std::sin(gradient.getAngle())};
        const float extent = std::max(std::fabs(size.x * direction.x) + std::fabs(size.y * direction.y), 0.000001F);
        const math::Vec2 axis = direction / extent;
        return {axis.x, axis.y, math::Vec2::dot(center - area.getCenter(), axis) + 0.5F, 0.0F};
    }
    case graphics::Gradient::Kind::Radial: {
        const math::Vec2 reach = gradient.getRadius() * size;
        return {middle.x, middle.y, 1.0F / std::max(reach.x, 0.000001F), 1.0F / std::max(reach.y, 0.000001F)};
    }
    case graphics::Gradient::Kind::Conic:
        break;
    }

    return {middle.x, middle.y, gradient.getAngle(), 0.0F};
}

// The border color is the color of the widest side, which every side draws without the sides variant.
BoxInstance2D::FrameRecord BoxInstance2D::makeFrame(const Part& part, float margin, float flags) noexcept {
    const math::Vec2 center = part.frame.getCenter();
    const math::Vec2 size = part.frame.getSize();
    const auto widest = static_cast<std::size_t>(std::ranges::max_element(part.widths) - part.widths.begin());
    const auto across = [&size](float length) { return size.x > 0.0F ? length / size.x : 0.0F; };
    const auto down = [&size](float length) { return size.y > 0.0F ? length / size.y : 0.0F; };
    FrameRecord record{
        .frame = {center.x, center.y, size.x * 0.5F, size.y * 0.5F},
        .form = {margin, flags},
        .fill = part.fill.toRgba8(),
        .border = part.colors[widest].toRgba8(),
        .widths = {unorm16(down(part.widths[0])), unorm16(across(part.widths[1])), unorm16(down(part.widths[2])), unorm16(across(part.widths[3]))},
        .radiiX = {},
    };
    for (std::size_t corner = 0; corner < part.radii.size(); ++corner) {
        record.radiiX[corner] = unorm16(across(part.radii[corner].x));
    }

    return record;
}

void BoxInstance2D::pack(std::span<GpuInstance2D> records, const Part& part, std::uint8_t features, float margin, Rows rows) {
    static_assert(sizeof(FrameRecord) == sizeof(GpuInstance2D) && sizeof(CornerRecord) == sizeof(GpuInstance2D) && sizeof(PaintRecord) == sizeof(GpuInstance2D));
    const float height = part.frame.height;
    CornerRecord corners{.radiiY = {}, .exponents = {}, .sides = {}, .dash = {part.dash, part.gap, part.style == Box2D::BorderStyle::Dotted ? 1.0F : 0.0F, 0.0F}};
    for (std::size_t index = 0; index < 4; ++index) {
        corners.radiiY[index] = unorm16(height > 0.0F ? part.radii[index].y / height : 0.0F);
        corners.exponents[index] = math::HalfFloat::fromFloat(part.exponents[index]);
        corners.sides[index] = part.colors[index].toRgba8();
    }

    records[0] = std::bit_cast<GpuInstance2D>(makeFrame(part, margin, 0.0F));
    records[1] = std::bit_cast<GpuInstance2D>(corners);
    if ((features & kGradientFeature) == 0) {
        return;
    }

    const math::Vec2 center = part.frame.getCenter();
    PaintRecord paint{.fill = {}, .border = {}, .paints = {kindOf(part.fillGradient), rows.fill, kindOf(part.borderGradient), rows.border}};
    if (part.fillGradient != nullptr) {
        paint.fill = placeGradient(*part.fillGradient, part.area, center);
    }

    if (part.borderGradient != nullptr) {
        paint.border = placeGradient(*part.borderGradient, part.area, center);
    }

    records[2] = std::bit_cast<GpuInstance2D>(paint);
}

// The deviation of the blur is half of it and never below half a pixel, and an inner shadow takes its spread inward.
void BoxInstance2D::packShadow(std::span<GpuInstance2D, kShadowRecords> records, const Part& part, const Box2D::Shadow& shadow, float margin) {
    static_assert(sizeof(ShadowRecord) == sizeof(GpuInstance2D));
    FrameRecord frame = makeFrame(part, margin, shadow.inset ? kInsetFlag : 0.0F);
    frame.fill = shadow.color.toRgba8();

    const float height = part.frame.height;
    const float spread = shadow.inset ? -shadow.spread : shadow.spread;
    ShadowRecord record{.radiiY = {}, .exponents = {}, .shadow = {shadow.offset.x, shadow.offset.y, std::max(shadow.blur, margin) * 0.5F, spread}, .unused = {}};
    for (std::size_t index = 0; index < 4; ++index) {
        record.radiiY[index] = unorm16(height > 0.0F ? part.radii[index].y / height : 0.0F);
        record.exponents[index] = math::HalfFloat::fromFloat(part.exponents[index]);
    }

    records[0] = std::bit_cast<GpuInstance2D>(frame);
    records[1] = std::bit_cast<GpuInstance2D>(record);
}

// An outer shadow reaches three deviations of its blur past the box it casts, which its offset moves and its spread grows, as its quad does.
math::Rect2D BoxInstance2D::getBounds(std::span<const GpuInstance2D> records, bool shadow) noexcept {
    const FrameRecord frame = std::bit_cast<FrameRecord>(records[0]);
    const math::Vec2 center{frame.frame[0], frame.frame[1]};
    const math::Vec2 half{frame.frame[2], frame.frame[3]};
    const float margin = frame.form[0];
    if (!shadow || frame.form[1] >= kInsetFlag) {
        return math::Rect2D::fromCenter(center, (half + math::Vec2{margin, margin}) * 2.0F);
    }

    const ShadowRecord record = std::bit_cast<ShadowRecord>(records[1]);
    const float spread = record.shadow[3];
    const float reach = 3.0F * record.shadow[2] + margin;
    const math::Vec2 caster = math::Vec2::max(half + math::Vec2{spread, spread}, {});
    return math::Rect2D::fromCenter(center + math::Vec2{record.shadow[0], record.shadow[1]}, (caster + math::Vec2{reach, reach}) * 2.0F);
}

} // namespace haylen::graphics2d
