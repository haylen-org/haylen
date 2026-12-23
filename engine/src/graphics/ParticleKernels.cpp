#include "haylen/graphics/ParticleKernels.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {

ParticleKernels::ParticleKernels(Device& value) : device(value) {}

void ParticleKernels::require(const Source& source) {
    if (source.package.empty()) {
        const std::string_view plugin = source.module.substr(0, source.module.rfind('.'));
        throw std::invalid_argument(std::format("The particle module \"{}\" of the plugin \"{}\" gives no compute program, so an emitter that simulates on the GPU cannot run it. Give the module a compute program, or simulate the emitter on the CPU.", source.module, plugin));
    }
}

const ComputeProgram& ParticleKernels::get(const Source& source) {
    for (const Kernel& kernel : kernels) {
        if (kernel.module == source.module && kernel.name == source.program && std::ranges::equal(kernel.package, source.package)) {
            return kernel.program;
        }
    }

    require(source);
    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(source.package.data()), source.package.size());
    ComputeProgram program(device, Shader::parse(bytes, std::format("the particle module \"{}\"", source.module)), source.program);
    const std::array<int, 3> workgroup = program.getWorkgroupSize(device);
    if (workgroup != std::array{kWorkgroupSize, 1, 1}) {
        throw std::invalid_argument(std::format("The compute program \"{}\" of the particle module \"{}\" runs workgroups of {} by {} by {} invocations, and the program of a module runs workgroups of {} by 1 by 1, one invocation for each particle.", source.program, source.module, workgroup[0], workgroup[1], workgroup[2], kWorkgroupSize));
    }

    std::erase_if(kernels, [&source](const Kernel& kernel) { return kernel.module == source.module; });
    kernels.push_back({.module = std::string(source.module), .package = {source.package.begin(), source.package.end()}, .name = std::string(source.program), .program = std::move(program)});
    return kernels.back().program;
}

} // namespace haylen::graphics
