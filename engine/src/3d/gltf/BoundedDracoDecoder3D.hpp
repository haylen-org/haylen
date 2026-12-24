#pragma once

#include <draco/compression/mesh/mesh_edgebreaker_decoder.h>
#include <draco/compression/mesh/mesh_sequential_decoder.h>
#include <draco/core/varint_decoding.h>

#include <algorithm>
#include <cstdint>
#include <type_traits>

namespace haylen::gltf {

// A decoder of Draco for one of its two methods, which checks what the data asks for before Draco makes room for it. A few bytes of a stream can name billions of triangles, vertices or values, while the accessors of the file tell how many its mesh holds.
template <typename Base> class BoundedDracoDecoder3D final : public Base {
  public:
    // The most that the data may give: the triangles and the vertices of the accessors, and the bytes that every attribute may take together.
    struct Bounds {
        std::uint64_t triangles = 0;
        std::uint64_t vertices = 0;
        std::uint64_t attributeBytes = 0;
    };

    enum class Excess : std::uint8_t { None, Geometry, Attributes };

    explicit BoundedDracoDecoder3D(const Bounds& value) noexcept : bounds(value) {}

    // What the data asked for past the bounds, which ended the decoding.
    [[nodiscard]] Excess getExcess() const noexcept {
        return excess;
    }

    // The bytes that the attributes of the decoded data took.
    [[nodiscard]] std::uint64_t getAttributeBytes() const noexcept {
        return attributeBytes;
    }

  protected:
    // The counts come first in the connectivity, so a copy of the buffer reads them and Draco reads them again. The decoder of the edgebreaker method bounds its vertices by its triangles itself.
    bool DecodeConnectivity() override {
        draco::DecoderBuffer counts(*this->buffer());
        std::uint32_t triangles = 0;
        std::uint32_t vertices = 0;
        if constexpr (std::is_same_v<Base, draco::MeshEdgebreakerDecoder>) {
            std::uint32_t split = 0;
            const bool named = this->bitstream_version() >= kVersion22 || readCount(counts, split, kVersion20);
            std::uint32_t encoded = 0;
            if (!named || !readCount(counts, encoded, kVersion20) || !readCount(counts, triangles, kVersion20)) {
                return false;
            }
        } else if (!readCount(counts, triangles, kVersion22) || !readCount(counts, vertices, kVersion22)) {
            return false;
        }

        if (triangles > bounds.triangles || vertices > bounds.vertices) {
            excess = Excess::Geometry;
            return false;
        }

        return Base::DecodeConnectivity();
    }

    // Every attribute of the data decodes, the ones that no accessor takes too, and each one takes four bytes for each component of its quantized form.
    bool DecodeAllAttributes() override {
        const auto points = static_cast<std::uint64_t>(this->point_cloud()->num_points());
        for (std::int32_t index = 0; index < this->point_cloud()->num_attributes(); ++index) {
            const draco::PointAttribute& attribute = *this->point_cloud()->attribute(index);
            const std::uint64_t quantized = std::uint64_t{attribute.num_components()} * sizeof(std::int32_t);
            attributeBytes += points * std::max(quantized, static_cast<std::uint64_t>(attribute.byte_stride()));
            if (attributeBytes > bounds.attributeBytes) {
                excess = Excess::Attributes;
                return false;
            }
        }

        return Base::DecodeAllAttributes();
    }

  private:
    static constexpr std::uint16_t kVersion20 = DRACO_BITSTREAM_VERSION(2, 0);
    static constexpr std::uint16_t kVersion22 = DRACO_BITSTREAM_VERSION(2, 2);

    // Reads a count, which the versions of the format before the one that packs it write in four bytes.
    [[nodiscard]] bool readCount(draco::DecoderBuffer& counts, std::uint32_t& count, std::uint16_t packedSince) const {
        return this->bitstream_version() < packedSince ? counts.Decode(&count) : draco::DecodeVarint(&count, &counts);
    }

    Bounds bounds;
    std::uint64_t attributeBytes = 0;
    Excess excess = Excess::None;
};

} // namespace haylen::gltf
