#include "graphics/ShaderPipeline.hpp"

#include <format>
#include <span>
#include <utility>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {

ShaderPipeline::ShaderPipeline(Shader source, std::string program, std::string_view prefix, std::optional<gpu::Device::PixelFormat> target) : shader(std::move(source)), name(std::move(program)), format(target) {
    core::Fnv1a<std::uint64_t> digest;
    digest.mix(prefix);
    digest.mix(name);
    if (format) {
        digest.mix(static_cast<std::uint64_t>(*format));
    }

    key = digest.getValue();
}

gpu::Device::Pipeline ShaderPipeline::get(Device& device) {
    throwFailure();
    const gpu::Device::Pipeline kept = shader.findPipeline(key);
    if (kept.isValid() && device.getGpu().getPipelineState(kept) == gpu::Device::PipelineState::Ready) {
        return kept;
    }

    return compile(device, nullptr);
}

// A pipeline that failed in the background compiles once more at once, since only that call says why it failed.
bool ShaderPipeline::advance(Device& device) {
    throwFailure();
    const gpu::Device::Pipeline kept = shader.findPipeline(key);
    if (!kept.isValid() && !shader.isProgramReady(device, name)) {
        return false;
    }

    const gpu::Device::Pipeline pipeline = kept.isValid() ? kept : compile(device, &device.getPipelineQueue());
    const gpu::Device::PipelineState progress = device.getGpu().getPipelineState(pipeline);
    if (progress == gpu::Device::PipelineState::Failed) {
        compile(device, nullptr);
    }

    return progress != gpu::Device::PipelineState::Compiling;
}

gpu::Device::Pipeline ShaderPipeline::compile(Device& device, core::SerialQueue* queue) {
    try {
        const Shader::Program& made = shader.getProgram(device, name);
        const std::string label = std::format("{}/{}", shader.getName(), name);
        if (!format) {
            return shader.keepPipeline(key, device.makeComputePipeline({.program = made.program.get(), .compileQueue = queue, .label = label}));
        }

        const gpu::Device::ColorTarget color{.format = *format};
        return shader.keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .compileQueue = queue, .label = label}));
    } catch (...) {
        failure = std::current_exception();
        failedVersion = shader.getVersion();
        throw;
    }
}

void ShaderPipeline::throwFailure() const {
    if (failure && failedVersion == shader.getVersion()) {
        std::rethrow_exception(failure);
    }
}

} // namespace haylen::graphics
