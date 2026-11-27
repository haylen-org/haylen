#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

// The pixels of render targets and the bytes of buffers that callers asked for, which copy once the frame that asked was submitted and reach their callbacks on the frame thread in a later frame.
class Readbacks final {
  public:
    void readTarget(const RenderTarget& target, Device::ReadCallback done);
    void readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, Device::BufferReadCallback done);

    // Starts the copies of the reads that the last frame asked for and hands over the finished ones, the pixels of targets through the task pool, which turns them into straight colors.
    void process(gpu::Device& gpu, core::JobSystem& jobs);

    // Drops every read that has not reached its callback, which never runs.
    void cancel() noexcept;

    [[nodiscard]] std::size_t getPendingCount() const noexcept {
        return reads.size() + bufferReads.size();
    }

  private:
    struct PendingRead {
        RenderTarget target;
        Device::ReadCallback done;
        std::unique_ptr<gpu::Device::Readback> copy{};
    };

    struct PendingBufferRead {
        Buffer buffer;
        std::size_t offset = 0;
        std::size_t size = 0;
        Device::BufferReadCallback done;
        std::unique_ptr<gpu::Device::Readback> copy{};
    };

    void processBufferReads(gpu::Device& gpu);

    std::vector<PendingRead> reads;
    std::vector<PendingBufferRead> bufferReads;
};

} // namespace haylen::graphics
