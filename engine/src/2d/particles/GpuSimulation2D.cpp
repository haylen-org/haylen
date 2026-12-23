#include "haylen/2d/particles/GpuSimulation2D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string_view>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::particles2d {

GpuSimulation2D::GpuSimulation2D(graphics::Device& graphicsDevice, graphics::FrameComposer& frameComposer) : device(graphicsDevice), composer(frameComposer) {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    if (!capabilities.compute) {
        reason = "the graphics API of this device runs no compute programs";
    } else if (!capabilities.indirectBuffers) {
        reason = "the graphics API of this device takes no indirect arguments";
    } else if (capabilities.maxComputeStorageBuffers < 4 || capabilities.maxWorkgroupInvocations < kWorkgroupSize) {
        reason = "the compute programs of this device bind fewer than four storage buffers or run fewer than 128 invocations in a workgroup";
    }
}

GpuSimulation2D::~GpuSimulation2D() = default;

void GpuSimulation2D::noteCpuSimulation() {
    if (noted || !reason) {
        return;
    }

    noted = true;
    core::Log::warning("The emitters of particles that ask for the simulation \"gpu\" simulate on the CPU, since {}.", *reason);
}

const graphics::ComputeProgram& GpuSimulation2D::getProgram(Program program) {
    if (reason) {
        throw std::logic_error("The particles of 2D have no GPU simulation on this device.");
    }

    if (programs.empty()) {
        const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getParticles2DShader(), "particles2d");
        for (const auto& named : core::EnumNames<Program>::kNames) {
            programs.emplace_back(device, shader, getProgramName(named.first));
        }
    }

    return programs[static_cast<std::size_t>(program)];
}

// The programs of the package take the names of `Program` in snake case after the prefix `particles2d_`.
std::string GpuSimulation2D::getProgramName(std::string_view program) {
    std::string name = "particles2d_";
    for (const char letter : program) {
        if (letter >= 'A' && letter <= 'Z') {
            name += '_';
            name += static_cast<char>(letter - 'A' + 'a');
        } else {
            name += letter;
        }
    }

    return name;
}

const graphics::ComputeProgram& GpuSimulation2D::getModuleProgram(std::string_view module, std::span<const std::byte> kernel, std::string_view program) {
    for (const ModuleProgram& made : modulePrograms) {
        if (made.module == module && made.name == program && std::ranges::equal(made.kernel, kernel)) {
            return made.program;
        }
    }

    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(kernel.data()), kernel.size());
    graphics::ComputeProgram compute(device, graphics::Shader::parse(bytes, std::format("the particle module \"{}\"", module)), program);
    const std::array<int, 3> workgroup = compute.getWorkgroupSize(device);
    if (workgroup[0] != kWorkgroupSize || workgroup[1] != 1 || workgroup[2] != 1) {
        throw std::invalid_argument(std::format("The compute program \"{}\" of the particle module \"{}\" runs workgroups of {} by {} by {} invocations, and the program of a module runs workgroups of 128 by 1 by 1, one invocation for each particle.", program, module, workgroup[0], workgroup[1], workgroup[2]));
    }

    std::erase_if(modulePrograms, [module](const ModuleProgram& made) { return made.module == module; });
    modulePrograms.push_back({.module = std::string(module), .kernel = {kernel.begin(), kernel.end()}, .name = std::string(program), .program = std::move(compute)});
    return modulePrograms.back().program;
}

void GpuSimulation2D::endFrame() noexcept {
    uniformOffset = 0;
    ++frame;
}

// A frame that outgrows the buffer moves on to a buffer twice as large, while the dispatches that read the old one keep it until the frame ends.
graphics::ComputeProgram::Resource GpuSimulation2D::writeUniforms(std::span<const std::byte> block) {
    const std::size_t slot = (block.size() + gpu::Device::kUniformBufferAlignment - 1) / gpu::Device::kUniformBufferAlignment * gpu::Device::kUniformBufferAlignment;
    if (!uniforms.isValid() || uniformOffset + slot > uniforms.getSize()) {
        const std::size_t size = std::max({uniforms.isValid() ? uniforms.getSize() * 2 : 0, kUniformSlots * gpu::Device::kUniformBufferAlignment, uniformOffset + slot});
        uniforms = device.createBuffer(size, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-particles2d-uniforms", .announcesLoss = false});
        uniformOffset = 0;
    }

    device.writeBuffer(uniforms, uniformOffset, block);
    graphics::ComputeProgram::Resource placed{.buffer = uniforms, .offset = uniformOffset};
    uniformOffset += slot;
    return placed;
}

} // namespace haylen::particles2d
