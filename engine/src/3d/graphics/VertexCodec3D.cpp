#include "3d/graphics/VertexCodec3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

bool VertexCodec3D::isDirection(MeshData3D::Semantic semantic) noexcept {
    return semantic == MeshData3D::Semantic::Normal || semantic == MeshData3D::Semantic::Tangent;
}

VertexCodec3D::Range VertexCodec3D::getRange(MeshData3D::Semantic semantic, MeshData3D::Format format) noexcept {
    if (format == MeshData3D::Format::Half) {
        return {.least = -math::HalfFloat::kLargest, .most = math::HalfFloat::kLargest};
    }

    if (semantic == MeshData3D::Semantic::Joints) {
        return {.least = 0.0F, .most = format == MeshData3D::Format::Byte ? kByteSteps : kShortSteps};
    }

    if (format == MeshData3D::Format::Full || isDirection(semantic) || semantic == MeshData3D::Semantic::Weights) {
        return {.least = std::numeric_limits<float>::lowest(), .most = std::numeric_limits<float>::max()};
    }

    return {.least = 0.0F, .most = 1.0F};
}

VertexCodec3D::Value VertexCodec3D::roundWeights(const Value& weights, float steps) noexcept {
    const float sum = weights[0] + weights[1] + weights[2] + weights[3];
    if (!(sum > 0.0F)) {
        return {};
    }

    Value rounded{};
    float left = steps;
    for (std::size_t place = 0; place < rounded.size(); ++place) {
        rounded[place] = std::round(weights[place] / sum * steps);
        left -= rounded[place];
    }

    *std::ranges::max_element(rounded) += left;
    for (float& weight : rounded) {
        weight /= steps;
    }

    return rounded;
}

// The normal lands on an octahedron, whose lower half folds over the corners of the square of its upper one.
math::Vec2 VertexCodec3D::foldNormal(math::Vec3 normal) noexcept {
    const float size = std::abs(normal.x) + std::abs(normal.y) + std::abs(normal.z);
    if (size == 0.0F) {
        return {};
    }

    const math::Vec2 place{normal.x / size, normal.y / size};
    if (normal.z >= 0.0F) {
        return place;
    }

    return {std::copysign(1.0F - std::abs(place.y), place.x), std::copysign(1.0F - std::abs(place.x), place.y)};
}

math::Vec3 VertexCodec3D::unfoldNormal(math::Vec2 folded) noexcept {
    math::Vec3 normal{folded.x, folded.y, 1.0F - std::abs(folded.x) - std::abs(folded.y)};
    const float under = std::max(-normal.z, 0.0F);
    normal.x -= std::copysign(under, normal.x);
    normal.y -= std::copysign(under, normal.y);
    return normal.getNormalized();
}

template <typename Number> void VertexCodec3D::writeSteps(const Value& value, std::size_t count, float steps, std::byte* target) {
    std::array<Number, 4> numbers{};
    for (std::size_t place = 0; place < count; ++place) {
        const float least = std::numeric_limits<Number>::is_signed ? -1.0F : 0.0F;
        numbers[place] = static_cast<Number>(std::lround(std::clamp(value[place], least, 1.0F) * steps));
    }

    std::memcpy(target, numbers.data(), count * sizeof(Number));
}

template <typename Number> VertexCodec3D::Value VertexCodec3D::readSteps(std::size_t count, float steps, const std::byte* source) {
    std::array<Number, 4> numbers{};
    std::memcpy(numbers.data(), source, count * sizeof(Number));
    Value value{};
    for (std::size_t place = 0; place < count; ++place) {
        value[place] = std::max(static_cast<float>(numbers[place]) / steps, -1.0F);
    }

    return value;
}

// The first three numbers take 10 bits each from the lowest on, from 0 for -1 to 1023 for 1, and the last one takes the top 2 bits.
void VertexCodec3D::writePacked(const Value& value, std::byte* target) {
    std::uint32_t bits = value[3] > 0.0F ? 3U << 30U : 0U;
    for (std::uint32_t place = 0; place < 3; ++place) {
        const float share = std::clamp(value[place], -1.0F, 1.0F) * 0.5F + 0.5F;
        bits |= static_cast<std::uint32_t>(std::lround(share * kPackedSteps)) << (place * 10U);
    }

    std::memcpy(target, &bits, sizeof(bits));
}

VertexCodec3D::Value VertexCodec3D::readPacked(const std::byte* source) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, source, sizeof(bits));
    Value value{0.0F, 0.0F, 0.0F, static_cast<float>(bits >> 30U) / 3.0F * 2.0F - 1.0F};
    for (std::uint32_t place = 0; place < 3; ++place) {
        value[place] = static_cast<float>((bits >> (place * 10U)) & 1023U) / kPackedSteps * 2.0F - 1.0F;
    }

    return value;
}

void VertexCodec3D::write(MeshData3D::Semantic semantic, MeshData3D::Format format, const Value& value, std::byte* target) {
    if (format == MeshData3D::Format::Octahedral) {
        const math::Vec2 folded = foldNormal({value[0], value[1], value[2]});
        writeSteps<std::int16_t>({folded.x, folded.y}, 2, kSignedShortSteps, target);
        return;
    }

    if (format == MeshData3D::Format::Packed) {
        writePacked(value, target);
        return;
    }

    switch (MeshData3D::getVertexFormat(semantic, format)) {
    case gpu::Device::VertexFormat::Half2:
    case gpu::Device::VertexFormat::Half4: {
        const bool position = semantic == MeshData3D::Semantic::Position;
        const std::array<std::uint16_t, 4> halves{math::HalfFloat::fromFloat(value[0]), math::HalfFloat::fromFloat(value[1]), math::HalfFloat::fromFloat(value[2]), math::HalfFloat::fromFloat(position ? 1.0F : value[3])};
        std::memcpy(target, halves.data(), MeshData3D::getValueSize(semantic, format));
        return;
    }
    case gpu::Device::VertexFormat::UShort2Normalized:
        writeSteps<std::uint16_t>(value, 2, kShortSteps, target);
        return;
    case gpu::Device::VertexFormat::Short4Normalized:
        writeSteps<std::int16_t>(value, 4, kSignedShortSteps, target);
        return;
    case gpu::Device::VertexFormat::Byte4Normalized:
        writeSteps<std::int8_t>(value, 4, kSignedByteSteps, target);
        return;
    case gpu::Device::VertexFormat::UShort4Normalized:
        writeSteps<std::uint16_t>(semantic == MeshData3D::Semantic::Weights ? roundWeights(value, kShortSteps) : value, 4, kShortSteps, target);
        return;
    case gpu::Device::VertexFormat::UByte4Normalized:
        writeSteps<std::uint8_t>(semantic == MeshData3D::Semantic::Weights ? roundWeights(value, kByteSteps) : value, 4, kByteSteps, target);
        return;
    case gpu::Device::VertexFormat::UShort4: {
        const std::array<std::uint16_t, 4> joints{static_cast<std::uint16_t>(value[0]), static_cast<std::uint16_t>(value[1]), static_cast<std::uint16_t>(value[2]), static_cast<std::uint16_t>(value[3])};
        std::memcpy(target, joints.data(), sizeof(joints));
        return;
    }
    case gpu::Device::VertexFormat::UByte4: {
        const std::array<std::uint8_t, 4> joints{static_cast<std::uint8_t>(value[0]), static_cast<std::uint8_t>(value[1]), static_cast<std::uint8_t>(value[2]), static_cast<std::uint8_t>(value[3])};
        std::memcpy(target, joints.data(), sizeof(joints));
        return;
    }
    default:
        std::memcpy(target, value.data(), MeshData3D::getValueSize(semantic, format));
        return;
    }
}

VertexCodec3D::Value VertexCodec3D::read(MeshData3D::Semantic semantic, MeshData3D::Format format, const std::byte* source) {
    if (format == MeshData3D::Format::Octahedral) {
        const Value folded = readSteps<std::int16_t>(2, kSignedShortSteps, source);
        const math::Vec3 normal = unfoldNormal({folded[0], folded[1]});
        return {normal.x, normal.y, normal.z};
    }

    if (format == MeshData3D::Format::Packed) {
        return readPacked(source);
    }

    switch (MeshData3D::getVertexFormat(semantic, format)) {
    case gpu::Device::VertexFormat::Half2:
    case gpu::Device::VertexFormat::Half4: {
        std::array<std::uint16_t, 4> halves{};
        std::memcpy(halves.data(), source, MeshData3D::getValueSize(semantic, format));
        return {math::HalfFloat::toFloat(halves[0]), math::HalfFloat::toFloat(halves[1]), math::HalfFloat::toFloat(halves[2]), math::HalfFloat::toFloat(halves[3])};
    }
    case gpu::Device::VertexFormat::UShort2Normalized:
        return readSteps<std::uint16_t>(2, kShortSteps, source);
    case gpu::Device::VertexFormat::Short4Normalized:
        return readSteps<std::int16_t>(4, kSignedShortSteps, source);
    case gpu::Device::VertexFormat::Byte4Normalized:
        return readSteps<std::int8_t>(4, kSignedByteSteps, source);
    case gpu::Device::VertexFormat::UShort4Normalized:
        return readSteps<std::uint16_t>(4, kShortSteps, source);
    case gpu::Device::VertexFormat::UByte4Normalized:
        return readSteps<std::uint8_t>(4, kByteSteps, source);
    case gpu::Device::VertexFormat::UShort4: {
        std::array<std::uint16_t, 4> joints{};
        std::memcpy(joints.data(), source, sizeof(joints));
        return {static_cast<float>(joints[0]), static_cast<float>(joints[1]), static_cast<float>(joints[2]), static_cast<float>(joints[3])};
    }
    case gpu::Device::VertexFormat::UByte4: {
        std::array<std::uint8_t, 4> joints{};
        std::memcpy(joints.data(), source, sizeof(joints));
        return {static_cast<float>(joints[0]), static_cast<float>(joints[1]), static_cast<float>(joints[2]), static_cast<float>(joints[3])};
    }
    default: {
        Value value{};
        std::memcpy(value.data(), source, MeshData3D::getValueSize(semantic, format));
        return value;
    }
    }
}

} // namespace haylen::graphics3d
