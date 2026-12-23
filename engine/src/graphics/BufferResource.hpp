#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {

// The GPU buffer behind a buffer handle, which goes to the graveyard of the device when the last handle goes away. The debug statistics count buffers with their bytes.
struct BufferResource {
    static debug::ObjectCounter& counter;

    GpuObject<gpu::Device::Buffer> buffer;
    std::size_t size = 0;
    Buffer::Usage usage{};
    Buffer::Update update = Buffer::Update::Immutable;
    std::string label;
    bool keepContent = true;
    bool announcesLoss = true;

    // Whether the bytes went with a lost GPU device and nothing filled the whole buffer since.
    bool emptied = false;
    debug::TrackedObject tracked{counter};

    BufferResource() = default;
    BufferResource(const BufferResource&) = delete;
    BufferResource& operator=(const BufferResource&) = delete;
};

} // namespace haylen::graphics
