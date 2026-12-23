#include "haylen/2d/particles/GpuSimulation2D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "2d/particles/GpuEmitter2D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/2d/graphics/MeshBuffer2D.hpp"
#include "haylen/2d/particles/Emitter.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::particles2d {

GpuSimulation2D::GpuSimulation2D(graphics::Device& device, graphics::FrameComposer& composer) : reason(graphics::ComputePrograms::getRefusal(device.getGpu().getCapabilities(), {.storageBuffers = 4, .invocations = kWorkgroupSize})), programs(device, composer, "particles2d", getNames(), [] { return graphics::Shader::parse(core::EmbeddedFiles::getParticles2DShader(), "particles2d"); }) {}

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
        return {.state = Support::State::Fallback, .reason = std::format("The particles that ask for the GPU simulate on the CPU, since {}.", *reason), .maxParticles = Emitter::kMaxParticles};
    }

    return {.maxParticles = getMaxParticles(0)};
}

// The particles themselves take the most bytes, or the vertices of their trails where they leave some.
std::size_t GpuSimulation2D::getMaxParticles(std::size_t trailLength) const noexcept {
    const std::size_t vertices = trailLength > 0 ? (trailLength + 1) * GpuEmitter2D::kTrailVertices * graphics2d::MeshBuffer2D::kVertexSize : 0;
    return std::min(Emitter::kMaxParticles, programs.getDevice().getGpu().getCapabilities().maxStorageBufferSize / std::max(GpuEmitter2D::kParticleBytes, vertices));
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

const graphics::ComputeProgram& GpuSimulation2D::getModuleProgram(std::string_view module, std::span<const std::byte> kernel, std::string_view program) {
    for (const ModuleProgram& made : modulePrograms) {
        if (made.module == module && made.name == program && std::ranges::equal(made.kernel, kernel)) {
            return made.program;
        }
    }

    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(kernel.data()), kernel.size());
    graphics::Device& device = programs.getDevice();
    graphics::ComputeProgram compute(device, graphics::Shader::parse(bytes, std::format("the particle module \"{}\"", module)), program);
    const std::array<int, 3> workgroup = compute.getWorkgroupSize(device);
    if (workgroup[0] != kWorkgroupSize || workgroup[1] != 1 || workgroup[2] != 1) {
        throw std::invalid_argument(std::format("The compute program \"{}\" of the particle module \"{}\" runs workgroups of {} by {} by {} invocations, and the program of a module runs workgroups of 128 by 1 by 1, one invocation for each particle.", program, module, workgroup[0], workgroup[1], workgroup[2]));
    }

    std::erase_if(modulePrograms, [module](const ModuleProgram& made) { return made.module == module; });
    modulePrograms.push_back({.module = std::string(module), .kernel = {kernel.begin(), kernel.end()}, .name = std::string(program), .program = std::move(compute)});
    return modulePrograms.back().program;
}

} // namespace haylen::particles2d
