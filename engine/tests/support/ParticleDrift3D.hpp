#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/ModuleClient.hpp"
#include "haylen/3d/particles/ModuleProvider.hpp"

namespace haylen::test {

// A module of 3D particles whose compute program, in the package `particles-drift3d` of `MaterialShaders`, carries every particle along `x` at 1.5 meters per second and never lets it grow older than half its life. It counts the updates that ask the CPU instead.
class ParticleDrift3D final : public particles3d::ModuleProvider {
  public:
    void update(const particles3d::ModuleClient::Step&) override {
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
