#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// The instance buffer behind a static sprite batch, which goes to the graveyard of the device when the last handle goes away. Batches count themselves with the bytes of their buffer as `StaticSpriteBatch2D` in the debug statistics.
struct StaticBatchResource2D {
    static debug::ObjectCounter& counter;

    graphics::GpuObject<gpu::Device::Buffer> buffer;
    std::size_t count = 0;
    graphics::Texture texture;
    math::Rect2D bounds{};

    // The submission of the renderer that last kept the batch alive until it ends.
    std::uint64_t retainEpoch = 0;
    debug::TrackedObject tracked{counter};

    StaticBatchResource2D() = default;
    StaticBatchResource2D(const StaticBatchResource2D&) = delete;
    StaticBatchResource2D& operator=(const StaticBatchResource2D&) = delete;
};

} // namespace haylen::graphics2d
