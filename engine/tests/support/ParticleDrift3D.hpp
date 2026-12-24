#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/3d/particles/Module3DProvider.hpp"

namespace haylen::test {

// A module of 3D particles whose compute program, of the source `particles-drift3d.glsl`, carries every particle along `x` at 1.5 meters per second and never lets it grow older than half its life. It counts the updates that ask the CPU instead.
class ParticleDrift3D final : public particles3d::Module3DProvider {
  public:
    void update(const particles3d::Module3DClient::Step&) override {
        ++updates;
    }

    [[nodiscard]] std::span<const std::byte> getKernel() noexcept override {
        return std::as_bytes(std::span(package));
    }

    [[nodiscard]] std::string_view getKernelProgram() noexcept override {
        return "particles_drift";
    }

    std::vector<std::uint8_t> package;
    int updates = 0;
};

} // namespace haylen::test
