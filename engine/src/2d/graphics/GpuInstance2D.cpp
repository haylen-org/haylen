#include "2d/graphics/GpuInstance2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <span>

#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics2d {

std::uint16_t GpuInstance2D::unorm16(float value) noexcept {
    return static_cast<std::uint16_t>(std::clamp(value, 0.0F, 1.0F) * 65535.0F + 0.5F);
}

std::uint32_t GpuInstance2D::scaleAlpha(std::uint32_t color, float amount) noexcept {
    const float alpha = static_cast<float>(color >> 24U) * amount;
    return (color & 0x00FFFFFFU) | (static_cast<std::uint32_t>(std::lround(std::clamp(alpha, 0.0F, 255.0F))) << 24U);
}

// The sprite shader reads bit 0 as a horizontal flip, bit 1 as a vertical flip and bit 2 as a diagonal flip.
std::uint8_t GpuInstance2D::flipBits(SpriteFlip2D flip) noexcept {
    return static_cast<std::uint8_t>((flip.horizontal ? 1U : 0U) | (flip.vertical ? 2U : 0U) | (flip.diagonal ? 4U : 0U));
}

std::uint8_t GpuInstance2D::unsignedByte(float value, float range) noexcept {
    return static_cast<std::uint8_t>(std::lround(std::clamp(value / range, 0.0F, 1.0F) * 255.0F));
}

// Stores a signed value as the two's complement byte the shaders decode.
std::uint8_t GpuInstance2D::signedByte(float value, float scale) noexcept {
    const long step = std::clamp(std::lround(value * scale), -127L, 127L);
    return static_cast<std::uint8_t>(step < 0 ? step + 256 : step);
}

GpuInstance2D GpuInstance2D::make(const graphics::TextureResource& texture, const SpriteInstance2D& sprite) noexcept {
    const auto width = static_cast<float>(texture.getWidth());
    const auto height = static_cast<float>(texture.getHeight());
    const math::Rect2D source = sprite.source.isEmpty() ? math::Rect2D{0.0F, 0.0F, width, height} : sprite.source;

    const float top = source.getTop() / height;
    const float bottom = source.getBottom() / height;

    // Most sprites and every glyph stand upright, so they skip the cosine.
    const std::uint8_t shortening = sprite.tilt == 0.0F ? std::uint8_t{0} : unsignedByte(1.0F - std::fabs(std::cos(sprite.tilt)), 1.0F);
    GpuInstance2D packed{
        .position = {sprite.position.x, sprite.position.y},
        .size = {sprite.size.x, sprite.size.y},
        .uv = {},
        .color = sprite.color.toRgba8(),
        .flash = sprite.flash.toRgba8(),
        .rotation = sprite.rotation,
        .parameters = {flipBits(sprite.flip), 0, 0, shortening},
        .pivot = {sprite.pivot.x, sprite.pivot.y},
    };
    const std::array<float, 4> corners{source.getLeft() / width, top, source.getRight() / width, bottom};
    const auto [lowest, highest] = std::minmax_element(corners.begin(), corners.end());
    if (*lowest >= 0.0F && *highest <= 1.0F) {
        for (std::size_t index = 0; index < corners.size(); ++index) {
            packed.uv[index] = unorm16(corners[index]);
        }

        return packed;
    }

    // A source past the texture spreads its coordinates over the smallest range of whole textures that holds them.
    const bool centered = *lowest < 0.0F;
    const float reach = centered ? 2.0F * std::max(-*lowest, *highest) : *highest;
    const int range = std::clamp(static_cast<int>(std::ceil(std::log2(reach))), 1, kMaxRange);
    const float span = std::ldexp(1.0F, range);
    const float shift = centered ? span * 0.5F : 0.0F;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        packed.uv[index] = unorm16((corners[index] + shift) / span);
    }

    packed.parameters[0] = static_cast<std::uint8_t>(packed.parameters[0] | static_cast<unsigned>(range << kRangeShift) | (centered ? kCenteredBit : 0U));
    return packed;
}

// The outline, a positive weight and the softness shrink together into the reach their bytes hold, and the text shader shrinks them again to what the field of the glyph reaches at its size on screen.
GpuInstance2D GpuInstance2D::makeGlyph(const graphics::TextureResource& texture, const SpriteInstance2D& glyph, const TextParameters& text) noexcept {
    const float reach = text.weight + text.outline + text.softness;
    const float fit = reach > kMaximumReach ? kMaximumReach / reach : 1.0F;
    GpuInstance2D packed = make(texture, glyph);
    packed.parameters[0] = unsignedByte(text.outline * fit, kUnsignedRange);
    packed.parameters[1] = unsignedByte(text.width > 0.0F ? text.weight * fit / text.width : 0.0F, kSpreadRange);
    packed.parameters[2] = signedByte(text.skew, kSkewScale);
    packed.parameters[3] = unsignedByte(text.softness * fit, kUnsignedRange);

    // A plain glyph has no outline to color, so the first byte of that color carries the spread of its field, without any alpha.
    if (text.spread > 0.0F && packed.isPlainGlyph()) {
        packed.flash = static_cast<std::uint32_t>(std::clamp(std::lround(text.spread), 1L, 255L));
    }

    return packed;
}

GpuInstance2D GpuInstance2D::makeParts(const PartColors2D& colors) noexcept {
    static_assert(sizeof(Parts) == sizeof(GpuInstance2D));
    return std::bit_cast<GpuInstance2D>(Parts{.colors = {colors.red.toRgba8(), colors.green.toRgba8(), colors.blue.toRgba8(), colors.yellow.toRgba8()}, .unused = {}});
}

GpuInstance2D GpuInstance2D::makeData(const SpriteData2D& data) noexcept {
    static_assert(sizeof(DataRecord) == sizeof(GpuInstance2D));
    return std::bit_cast<GpuInstance2D>(DataRecord{.values = {data.values[0], data.values[1], data.values[2], data.values[3]}, .texture = static_cast<float>(data.texture), .unused = {}});
}

std::size_t GpuInstance2D::getDataTexture() const noexcept {
    return static_cast<std::size_t>(std::bit_cast<DataRecord>(*this).texture);
}

GpuInstance2D GpuInstance2D::makeGradient(const text::Gradient& gradient, math::Vec2 axis, float base) noexcept {
    static_assert(sizeof(GradientRecord) == sizeof(GpuInstance2D));
    const std::span<const text::Gradient::Stop> stops = gradient.getStops();
    GradientRecord record{.line = {axis.x, axis.y, base}, .colors = {}, .offsets = {}, .unused = {}};
    for (std::size_t index = 0; index < text::Gradient::kMaxStops; ++index) {
        const text::Gradient::Stop& stop = stops[std::min(index, stops.size() - 1)];
        record.colors[index] = stop.color.toRgba8();
        record.offsets[index] = unorm16(stop.offset);
    }

    return std::bit_cast<GpuInstance2D>(record);
}

GpuInstance2D GpuInstance2D::makeEffect(const SpriteEffect2D& effect, math::Vec2 sourceSize) noexcept {
    static_assert(sizeof(Effect) == sizeof(GpuInstance2D));
    const float reach = std::max(effect.outlineWidth, effect.glowSize) + 1.0F;
    return std::bit_cast<GpuInstance2D>(Effect{
        .colors = {effect.dissolveColor.toRgba8(), effect.outlineColor.toRgba8(), effect.glowColor.toRgba8()},
        .amounts = {unsignedByte(effect.dissolve, 1.0F), unsignedByte(effect.dissolveEdge, 1.0F), unsignedByte(effect.dissolveSize, SpriteEffect2D::kMaxReach), 0},
        .reach = {reach / std::max(sourceSize.x, 1.0F), reach / std::max(sourceSize.y, 1.0F)},
        .widths = {effect.outlineWidth, effect.glowSize},
        .unused = {},
    });
}

GpuInstance2D GpuInstance2D::makeShape(const Shape2D& shape, float margin) noexcept {
    static_assert(sizeof(ShapeRecord) == sizeof(GpuInstance2D));
    const math::Vec2 center = shape.bounds.getCenter();
    const math::Vec2 half = shape.bounds.getSize() * 0.5F;
    const float shorter = std::min(half.x, half.y);
    const auto share = [shorter](float value) { return unorm16(shorter > 0.0F ? value / shorter : 0.0F); };
    const float turned = std::fmod(shape.startAngle, math::Math::kTau);
    const float start = turned < 0.0F ? turned + math::Math::kTau : turned;
    const auto flags = static_cast<std::uint16_t>(shape.kind == Shape2D::Kind::Ellipse ? kEllipseFlag : 0U);
    return std::bit_cast<GpuInstance2D>(ShapeRecord{
        .center = {center.x, center.y},
        .halfSize = {half.x, half.y},
        .rotation = shape.rotation,
        .reach = {math::HalfFloat::fromFloat(shape.softness), math::HalfFloat::fromFloat(margin)},
        .colors = {shape.color.toRgba8(), shape.borderColor.toRgba8()},
        .form = {share(shape.borderWidth), unorm16(shape.sweep / math::Math::kTau), unorm16(start / math::Math::kTau), flags},
        .radii = {share(shape.radii[0]), share(shape.radii[1]), share(shape.radii[2]), share(shape.radii[3])},
    });
}

void GpuInstance2D::fade(float amount) noexcept {
    color = scaleAlpha(color, amount);
}

void GpuInstance2D::fadeShape(float amount) noexcept {
    ShapeRecord record = std::bit_cast<ShapeRecord>(*this);
    for (std::uint32_t& value : record.colors) {
        value = scaleAlpha(value, amount);
    }

    *this = std::bit_cast<GpuInstance2D>(record);
}

bool GpuInstance2D::isEvenShape() const noexcept {
    const ShapeRecord record = std::bit_cast<ShapeRecord>(*this);
    return record.form[3] != kEllipseFlag || record.halfSize[0] == record.halfSize[1];
}

bool GpuInstance2D::isPlainGlyph() const noexcept {
    return parameters[0] == 0 && parameters[1] == 0 && parameters[3] == 0 && (flash >> 24U) == 0;
}

std::array<math::Vec2, 4> GpuInstance2D::getCorners() const noexcept {
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    std::array<math::Vec2, 4> corners{math::Vec2{0.0F, 0.0F}, math::Vec2{1.0F, 0.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{0.0F, 1.0F}};
    for (math::Vec2& corner : corners) {
        const math::Vec2 local = (corner - math::Vec2{pivot[0], pivot[1]}) * math::Vec2{size[0], size[1]};
        corner = math::Vec2{position[0] + local.x * cosine - local.y * sine, position[1] + local.x * sine + local.y * cosine};
    }

    return corners;
}

math::Rect2D GpuInstance2D::getBounds() const noexcept {
    const float skew = static_cast<float>(static_cast<std::int8_t>(parameters[2])) / kSkewScale;
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    const math::Vec2 origin{position[0], position[1]};
    std::array<math::Vec2, 5> points{math::Vec2{0.0F, 0.0F}, math::Vec2{1.0F, 0.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{0.0F, 1.0F}, origin};
    for (std::size_t index = 0; index < 4; ++index) {
        math::Vec2 local = (points[index] - math::Vec2{pivot[0], pivot[1]}) * math::Vec2{size[0], size[1]};
        local.x -= skew * local.y;
        points[index] = origin + math::Vec2{local.x * cosine - local.y * sine, local.x * sine + local.y * cosine};
    }

    return math::Geometry2D::bounds(points);
}

math::Rect2D GpuInstance2D::getShapeBounds() const noexcept {
    const ShapeRecord record = std::bit_cast<ShapeRecord>(*this);
    const float margin = math::HalfFloat::toFloat(record.reach[1]);
    const math::Vec2 half{record.halfSize[0] + margin, record.halfSize[1] + margin};
    const float cosine = std::abs(std::cos(record.rotation));
    const float sine = std::abs(std::sin(record.rotation));
    const math::Vec2 extent{half.x * cosine + half.y * sine, half.x * sine + half.y * cosine};
    return math::Rect2D::fromCenter(math::Vec2{record.center[0], record.center[1]}, extent * 2.0F);
}

} // namespace haylen::graphics2d
