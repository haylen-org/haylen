#pragma once

#include <cstdint>
#include <span>

#include <webgpu/webgpu.h>

namespace haylen::gpu::webgpu {

// The draws of the WebGPU device, which record into the render pass that is open or into the render bundle that the device encodes, whose encoders take the same commands through functions of their own.
class DrawEncoder final {
  public:
    void open(WGPURenderPassEncoder encoder) noexcept;
    void open(WGPURenderBundleEncoder encoder) noexcept;
    void close() noexcept;

    void setPipeline(WGPURenderPipeline pipeline) const;
    void setVertexBuffer(std::uint32_t slot, WGPUBuffer buffer, std::uint64_t offset) const;
    void setIndexBuffer(WGPUBuffer buffer, WGPUIndexFormat format, std::uint64_t offset) const;
    void setBindGroup(std::uint32_t index, WGPUBindGroup group, std::span<const std::uint32_t> offsets) const;
    void draw(std::uint32_t count, std::uint32_t instances, std::uint32_t first) const;
    void drawIndexed(std::uint32_t count, std::uint32_t instances, std::uint32_t first) const;
    void drawIndirect(WGPUBuffer buffer, std::uint64_t offset) const;
    void drawIndexedIndirect(WGPUBuffer buffer, std::uint64_t offset) const;

  private:
    WGPURenderPassEncoder pass = nullptr;
    WGPURenderBundleEncoder bundle = nullptr;
};

} // namespace haylen::gpu::webgpu
