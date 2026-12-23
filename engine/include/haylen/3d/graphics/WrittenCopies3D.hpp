#pragma once

#include <cstddef>

#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

// The copies of a mesh that a compute program writes, so a batch of a million copies draws without a number of them on the CPU: a buffer of the usages `storage` and `vertex` with a record for each copy, which the block `haylen_copies3d` of the library `haylen/3d/copies3d.glsl` writes, how many records the batch draws from the first one on, and the box in the world that holds every copy, by which views leave the batch out. A record holds the place of its copy in the world, whatever the transform of the instance. A record of zeros draws nothing, so a program that ends copies clears their records and the count stays an upper bound.
struct WrittenCopies3D {
    static constexpr std::size_t kRecordSize = 144;

    // The most copies of one batch, whose numbers the shells of a surface pack beside their own.
    static constexpr std::size_t kMaxCount = std::size_t{1} << 24U;

    graphics::Buffer records{};
    std::size_t count = 0;
    math::Box3D bounds{};

    // Throws `std::invalid_argument` with a sentence that names what the buffer, the count or the box lacks.
    void check() const;
};

} // namespace haylen::graphics3d
