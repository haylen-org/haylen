#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/ComputeProgram.hpp"

namespace haylen::graphics {

class Device;

// The compute programs that the modules of particles of plugins give, which the emitters of a dimension that simulate on the GPU run over their particles. Every emitter that names a module shares its program while the module gives the same shader package.
class ParticleKernels final {
  public:
    // The invocations of a workgroup of every program, one for each particle.
    static constexpr int kWorkgroupSize = 128;

    // What a module gives: its name, which starts with the id of its plugin and a dot, the bytes of its shader package and the name of its compute program in the package.
    struct Source {
        std::string_view module;
        std::span<const std::byte> package;
        std::string_view program;
    };

    explicit ParticleKernels(Device& value);

    ParticleKernels(const ParticleKernels&) = delete;
    ParticleKernels& operator=(const ParticleKernels&) = delete;

    // Throws `std::invalid_argument` with a sentence that names the module and its plugin when the module gives no compute program.
    static void require(const Source& source);

    // The program of the module, which stays valid as a copy. Throws `std::invalid_argument` with a sentence that names the module for one without a compute program, a package that does not read, a program that is missing or a program that runs other workgroups.
    [[nodiscard]] const ComputeProgram& get(const Source& source);

  private:
    // The program of a module with the package it came from.
    struct Kernel {
        std::string module;
        std::vector<std::byte> package;
        std::string name;
        ComputeProgram program;
    };

    Device& device;
    std::vector<Kernel> kernels;
};

} // namespace haylen::graphics
