#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/3d/particles/Module3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"

namespace haylen::test {

// A module of 3D particles whose compute program, of the source `particles-drift3d.glsl`, carries every particle along `x` at the speed of its option `speed`, 1.5 meters per second by default, and never lets it grow older than half its life. It counts the updates that ask the CPU instead.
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

    void listOptions(HaylenSink options) noexcept override {
        const HaylenParticles3DModule3DOption speed{.header = {.type = HAYLEN_PARTICLES3D_MODULE3D_OPTION_TYPE, .flags = 0, .next = nullptr}, .name = {.data = "speed", .size = 5}, .value = {.x = 1.5F, .y = 0.0F, .z = 0.0F, .w = 0.0F}, .size = 1};
        options.write(options.user, &speed);
    }

    std::vector<std::uint8_t> package;
    int updates = 0;
};

} // namespace haylen::test
