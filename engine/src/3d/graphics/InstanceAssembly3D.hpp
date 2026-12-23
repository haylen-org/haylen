#pragma once

#include <cstdint>
#include <limits>
#include <span>

#include "3d/graphics/InstanceRecord3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Assembles the matrices, the tints and the custom data of the records of many instances in one call, over the vector instructions of the batch math. The links of a record, its directory, its attributes and its identity, stay as they are.
class InstanceAssembly3D final {
  public:
    // The data of the instances of a world by their places, with their tints in linear light and the world matrices of the frame before, and the places whose records it assembles.
    struct Instances {
        std::span<const std::uint32_t> places;
        std::span<const math::Mat4> transforms;
        std::span<const math::Mat4> previous;
        std::span<const math::Color> tints;
        std::span<const math::Vec4> customData;
    };

    // The copies of the batch of an instance, each placed by the matrix of the instance and tinted by both tints in linear light. A batch without tints keeps the tint of the instance, and one without custom data its custom data. The matrices of `placed` are those that the copies had in the frame before, which a fresh batch lacks, and take the ones of this frame.
    struct Copies {
        static constexpr std::uint32_t kHidden = std::numeric_limits<std::uint32_t>::max();

        const math::Mat4& model;
        math::Color tint{};
        math::Vec4 instanceData{};
        std::span<const math::Mat4> transforms;
        std::span<const math::Color> tints;
        std::span<const math::Vec4> customData;

        // The record of each copy, `kHidden` for one that does not draw.
        std::span<const std::uint32_t> records;
        std::span<math::Mat4> placed;
        bool fresh = false;
    };

    // Writes the record of each place, `records[place]`.
    static void writeInstances(const Instances& instances, std::span<InstanceRecord3D> records) noexcept;

    // Writes the records of the copies that draw and returns whether one of them moved since the frame before.
    [[nodiscard]] static bool writeCopies(const Copies& copies, std::span<InstanceRecord3D> records) noexcept;
};

} // namespace haylen::graphics3d
