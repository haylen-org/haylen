#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

// The pixels and the light of render targets and the bytes of buffers that callers asked for, which copy once the frame that asked was submitted and reach their callbacks on the frame thread in a later frame.
class Readbacks final {
  public:
    // What receives the read of a target: its pixels as an image or its light as floats.
    using TargetCallback = std::variant<Device::ReadCallback, Device::LightReadCallback>;

    void readTarget(const RenderTarget& target, TargetCallback done);
    void readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, Device::BufferReadCallback done);

    // Starts the copies of the reads that the last frame asked for and hands over the finished ones through the task pool, which turns pixels into straight colors with the top row first and puts the top row of light first.
    void process(gpu::Device& gpu, core::JobSystem& jobs);

    // Drops every read that has not reached its callback, which never runs.
    void cancel() noexcept;

    [[nodiscard]] std::size_t getPendingCount() const noexcept {
        return reads.size() + bufferReads.size();
    }

  private:
    struct PendingRead {
        RenderTarget target;
        TargetCallback done;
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
    [[nodiscard]] static gpu::Device::ReadbackLayout getLayout(const TargetCallback& done) noexcept;
    static void deliver(core::JobSystem& jobs, std::vector<std::uint8_t> copied, int width, int height, bool flipped, TargetCallback done);
    [[nodiscard]] static Device::TargetLight makeLight(const std::vector<std::uint8_t>& copied, int width, int height, bool flipped);
    static void fail(TargetCallback& done, const std::string& error);

    std::vector<PendingRead> reads;
    std::vector<PendingBufferRead> bufferReads;
};

} // namespace haylen::graphics
