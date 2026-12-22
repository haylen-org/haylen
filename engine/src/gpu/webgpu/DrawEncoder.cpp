#include "gpu/webgpu/DrawEncoder.hpp"

namespace haylen::gpu::webgpu {

void DrawEncoder::open(WGPURenderPassEncoder encoder) noexcept {
    pass = encoder;
    bundle = nullptr;
}

void DrawEncoder::open(WGPURenderBundleEncoder encoder) noexcept {
    pass = nullptr;
    bundle = encoder;
}

void DrawEncoder::close() noexcept {
    pass = nullptr;
    bundle = nullptr;
}

void DrawEncoder::setPipeline(WGPURenderPipeline pipeline) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderSetPipeline(pass, pipeline);
        return;
    }

    wgpuRenderBundleEncoderSetPipeline(bundle, pipeline);
}

void DrawEncoder::setVertexBuffer(std::uint32_t slot, WGPUBuffer buffer, std::uint64_t offset) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderSetVertexBuffer(pass, slot, buffer, offset, WGPU_WHOLE_SIZE);
        return;
    }

    wgpuRenderBundleEncoderSetVertexBuffer(bundle, slot, buffer, offset, WGPU_WHOLE_SIZE);
}

void DrawEncoder::setIndexBuffer(WGPUBuffer buffer, WGPUIndexFormat format, std::uint64_t offset) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderSetIndexBuffer(pass, buffer, format, offset, WGPU_WHOLE_SIZE);
        return;
    }

    wgpuRenderBundleEncoderSetIndexBuffer(bundle, buffer, format, offset, WGPU_WHOLE_SIZE);
}

void DrawEncoder::setBindGroup(std::uint32_t index, WGPUBindGroup group, std::span<const std::uint32_t> offsets) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderSetBindGroup(pass, index, group, offsets.size(), offsets.data());
        return;
    }

    wgpuRenderBundleEncoderSetBindGroup(bundle, index, group, offsets.size(), offsets.data());
}

void DrawEncoder::draw(std::uint32_t count, std::uint32_t instances, std::uint32_t first) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderDraw(pass, count, instances, first, 0);
        return;
    }

    wgpuRenderBundleEncoderDraw(bundle, count, instances, first, 0);
}

void DrawEncoder::drawIndexed(std::uint32_t count, std::uint32_t instances, std::uint32_t first) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderDrawIndexed(pass, count, instances, first, 0, 0);
        return;
    }

    wgpuRenderBundleEncoderDrawIndexed(bundle, count, instances, first, 0, 0);
}

void DrawEncoder::drawIndirect(WGPUBuffer buffer, std::uint64_t offset) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderDrawIndirect(pass, buffer, offset);
        return;
    }

    wgpuRenderBundleEncoderDrawIndirect(bundle, buffer, offset);
}

void DrawEncoder::drawIndexedIndirect(WGPUBuffer buffer, std::uint64_t offset) const {
    if (pass != nullptr) {
        wgpuRenderPassEncoderDrawIndexedIndirect(pass, buffer, offset);
        return;
    }

    wgpuRenderBundleEncoderDrawIndexedIndirect(bundle, buffer, offset);
}

} // namespace haylen::gpu::webgpu
