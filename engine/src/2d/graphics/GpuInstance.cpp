#include "2d/graphics/GpuInstance.hpp"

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

std::uint16_t GpuInstance::unorm16(float value) noexcept {
    return static_cast<std::uint16_t>(std::clamp(value, 0.0F, 1.0F) * 65535.0F + 0.5F);
}

std::uint32_t GpuInstance::scaleAlpha(std::uint32_t color, float amount) noexcept {
    const float alpha = static_cast<float>(color >> 24U) * amount;
    return (color & 0x00FFFFFFU) | (static_cast<std::uint32_t>(std::lround(std::clamp(alpha, 0.0F, 255.0F))) << 24U);
}

// The sprite shader reads bit 0 as a horizontal flip, bit 1 as a vertical flip and bit 2 as a diagonal flip.
std::uint8_t GpuInstance::flipBits(SpriteFlip flip) noexcept {
    return static_cast<std::uint8_t>((flip.horizontal ? 1U : 0U) | (flip.vertical ? 2U : 0U) | (flip.diagonal ? 4U : 0U));
}

std::uint8_t GpuInstance::unsignedByte(float value, float range) noexcept {
    return static_cast<std::uint8_t>(std::lround(std::clamp(value / range, 0.0F, 1.0F) * 255.0F));
}

// Stores a signed value as the two's complement byte the shaders decode.
std::uint8_t GpuInstance::signedByte(float value, float scale) noexcept {
    const long step = std::clamp(std::lround(value * scale), -127L, 127L);
    return static_cast<std::uint8_t>(step < 0 ? step + 256 : step);
}

GpuInstance GpuInstance::make(const graphics::TextureResource& texture, const SpriteInstance& sprite) noexcept {
    const auto width = static_cast<float>(texture.getWidth());
    const auto height = static_cast<float>(texture.getHeight());
    const math::Rect source = sprite.source.isEmpty() ? math::Rect{0.0F, 0.0F, width, height} : sprite.source;

    float top = source.getTop() / height;
    float bottom = source.getBottom() / height;
    if (texture.isFlipped()) {
        top = 1.0F - top;
        bottom = 1.0F - bottom;
    }

    const std::uint8_t shortening = unsignedByte(1.0F - std::fabs(std::cos(sprite.tilt)), 1.0F);
    GpuInstance packed{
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
GpuInstance GpuInstance::makeGlyph(const graphics::TextureResource& texture, const SpriteInstance& glyph, const TextParameters& text) noexcept {
    const float reach = text.weight + text.outline + text.softness;
    const float fit = reach > kMaximumReach ? kMaximumReach / reach : 1.0F;
    GpuInstance packed = make(texture, glyph);
    packed.parameters[0] = unsignedByte(text.outline * fit, kUnsignedRange);
    packed.parameters[1] = unsignedByte(text.width > 0.0F ? text.weight * fit / text.width : 0.0F, kSpreadRange);
    packed.parameters[2] = signedByte(text.skew, kSkewScale);
    packed.parameters[3] = unsignedByte(text.softness * fit, kUnsignedRange);
    return packed;
}

GpuInstance GpuInstance::makeParts(const PartColors& colors) noexcept {
    static_assert(sizeof(Parts) == sizeof(GpuInstance));
    return std::bit_cast<GpuInstance>(Parts{.colors = {colors.red.toRgba8(), colors.green.toRgba8(), colors.blue.toRgba8(), colors.yellow.toRgba8()}, .unused = {}});
}

GpuInstance GpuInstance::makeData(const SpriteData& data) noexcept {
    static_assert(sizeof(DataRecord) == sizeof(GpuInstance));
    return std::bit_cast<GpuInstance>(DataRecord{.values = {data.values[0], data.values[1], data.values[2], data.values[3]}, .texture = static_cast<float>(data.texture), .unused = {}});
}

std::size_t GpuInstance::getDataTexture() const noexcept {
    return static_cast<std::size_t>(std::bit_cast<DataRecord>(*this).texture);
}

GpuInstance GpuInstance::makeGradient(const text::Gradient& gradient, math::Vec2 axis, float base) noexcept {
    static_assert(sizeof(GradientRecord) == sizeof(GpuInstance));
    const std::span<const text::Gradient::Stop> stops = gradient.getStops();
    GradientRecord record{.line = {axis.x, axis.y, base}, .colors = {}, .offsets = {}, .unused = {}};
    for (std::size_t index = 0; index < text::Gradient::kMaxStops; ++index) {
        const text::Gradient::Stop& stop = stops[std::min(index, stops.size() - 1)];
        record.colors[index] = stop.color.toRgba8();
        record.offsets[index] = unorm16(stop.offset);
    }

    return std::bit_cast<GpuInstance>(record);
}

GpuInstance GpuInstance::makeEffect(const SpriteEffect& effect, math::Vec2 sourceSize) noexcept {
    static_assert(sizeof(Effect) == sizeof(GpuInstance));
    const float reach = std::max(effect.outlineWidth, effect.glowSize) + 1.0F;
    return std::bit_cast<GpuInstance>(Effect{
        .colors = {effect.dissolveColor.toRgba8(), effect.outlineColor.toRgba8(), effect.glowColor.toRgba8()},
        .amounts = {unsignedByte(effect.dissolve, 1.0F), unsignedByte(effect.dissolveEdge, 1.0F), unsignedByte(effect.dissolveSize, SpriteEffect::kMaxReach), 0},
        .reach = {reach / std::max(sourceSize.x, 1.0F), reach / std::max(sourceSize.y, 1.0F)},
        .widths = {effect.outlineWidth, effect.glowSize},
        .unused = {},
    });
}

GpuInstance GpuInstance::makeShape(const Shape& shape, float margin, bool flipped) noexcept {
    static_assert(sizeof(ShapeRecord) == sizeof(GpuInstance));
    const math::Vec2 center = shape.bounds.getCenter();
    const math::Vec2 half = shape.bounds.getSize() * 0.5F;
    const float shorter = std::min(half.x, half.y);
    const auto share = [shorter](float value) { return unorm16(shorter > 0.0F ? value / shorter : 0.0F); };
    const float turned = std::fmod(shape.startAngle, math::Math::kTau);
    const float start = turned < 0.0F ? turned + math::Math::kTau : turned;
    const auto flags = static_cast<std::uint16_t>((shape.kind == Shape::Kind::Ellipse ? kEllipseFlag : 0U) | (flipped ? kFlippedFlag : 0U));
    return std::bit_cast<GpuInstance>(ShapeRecord{
        .center = {center.x, center.y},
        .halfSize = {half.x, half.y},
        .rotation = shape.rotation,
        .reach = {math::HalfFloat::fromFloat(shape.softness), math::HalfFloat::fromFloat(margin)},
        .colors = {shape.color.toRgba8(), shape.borderColor.toRgba8()},
        .form = {share(shape.borderWidth), unorm16(shape.sweep / math::Math::kTau), unorm16(start / math::Math::kTau), flags},
        .radii = {share(shape.radii[0]), share(shape.radii[1]), share(shape.radii[2]), share(shape.radii[3])},
    });
}

void GpuInstance::fade(float amount) noexcept {
    color = scaleAlpha(color, amount);
}

void GpuInstance::fadeShape(float amount) noexcept {
    ShapeRecord record = std::bit_cast<ShapeRecord>(*this);
    for (std::uint32_t& value : record.colors) {
        value = scaleAlpha(value, amount);
    }

    *this = std::bit_cast<GpuInstance>(record);
}

bool GpuInstance::isPlainGlyph() const noexcept {
    return parameters[0] == 0 && parameters[1] == 0 && parameters[3] == 0 && (flash >> 24U) == 0;
}

std::array<math::Vec2, 4> GpuInstance::getCorners() const noexcept {
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    std::array<math::Vec2, 4> corners{math::Vec2{0.0F, 0.0F}, math::Vec2{1.0F, 0.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{0.0F, 1.0F}};
    for (math::Vec2& corner : corners) {
        const math::Vec2 local = (corner - math::Vec2{pivot[0], pivot[1]}) * math::Vec2{size[0], size[1]};
        corner = math::Vec2{position[0] + local.x * cosine - local.y * sine, position[1] + local.x * sine + local.y * cosine};
    }

    return corners;
}

math::Rect GpuInstance::getBounds() const noexcept {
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

math::Rect GpuInstance::getShapeBounds() const noexcept {
    const ShapeRecord record = std::bit_cast<ShapeRecord>(*this);
    const float margin = math::HalfFloat::toFloat(record.reach[1]);
    const math::Vec2 half{record.halfSize[0] + margin, record.halfSize[1] + margin};
    const float cosine = std::abs(std::cos(record.rotation));
    const float sine = std::abs(std::sin(record.rotation));
    const math::Vec2 extent{half.x * cosine + half.y * sine, half.x * sine + half.y * cosine};
    return math::Rect::fromCenter(math::Vec2{record.center[0], record.center[1]}, extent * 2.0F);
}

} // namespace haylen::graphics2d
