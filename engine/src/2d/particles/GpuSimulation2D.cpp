#include "haylen/2d/particles/GpuSimulation2D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string_view>

#include "2d/particles/GpuEmitter2D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/2d/graphics/MeshBuffer2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::particles2d {

GpuSimulation2D::GpuSimulation2D(graphics::Device& device, graphics::FrameComposer& composer) : reason(graphics::ComputePrograms::getRefusal(device.getGpu().getCapabilities(), {.storageBuffers = 4, .invocations = kWorkgroupSize})), programs(device, composer, "particles2d", getNames(), [] { return graphics::Shader::parse(core::EmbeddedFiles::getParticles2DShader(), "particles2d"); }), moduleKernels(device) {}

GpuSimulation2D::~GpuSimulation2D() = default;

void GpuSimulation2D::noteCpuSimulation() {
    if (noted || !reason) {
        return;
    }

    noted = true;
    core::Log::warning("The emitters of particles that ask for the simulation \"gpu\" simulate on the CPU, since {}.", *reason);
}

GpuSimulation2D::Support GpuSimulation2D::getSupport() const {
    if (reason) {
        return {.state = Support::State::Fallback, .reason = std::format("The particles that ask for the GPU simulate on the CPU, since {}.", *reason), .maxParticles = ParticleEmitter2D::kMaxParticles};
    }

    return {.maxParticles = getMaxParticles(0)};
}

// The particles themselves take the most bytes, or the vertices of their trails where they leave some.
std::size_t GpuSimulation2D::getMaxParticles(std::size_t trailLength) const noexcept {
    const std::size_t vertices = trailLength > 0 ? (trailLength + 1) * GpuEmitter2D::kTrailVertices * graphics2d::MeshBuffer2D::kVertexSize : 0;
    return std::min(ParticleEmitter2D::kMaxParticles, programs.getDevice().getGpu().getCapabilities().maxStorageBufferSize / std::max(GpuEmitter2D::kParticleBytes, vertices));
}

void GpuSimulation2D::noteFewerParticles(std::size_t asked, std::size_t held) {
    if (notedFewer) {
        return;
    }

    notedFewer = true;
    core::Log::warning("An emitter of 2D particles asks for {} particles and holds {}, the most that the GPU simulates on this device.", asked, held);
}

const graphics::ComputeProgram& GpuSimulation2D::getProgram(Program program) {
    if (reason) {
        throw std::logic_error("The particles of 2D have no GPU simulation on this device.");
    }

    return programs.get(static_cast<std::size_t>(program));
}

std::vector<std::string_view> GpuSimulation2D::getNames() {
    std::vector<std::string_view> names;
    for (const auto& named : core::EnumNames<Program>::kNames) {
        names.push_back(named.first);
    }

    return names;
}

} // namespace haylen::particles2d
