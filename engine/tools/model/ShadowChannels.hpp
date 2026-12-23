#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// Shares the four channels of the shadow masks of a bake between its mixed lights, so no two lights whose light reaches one place of the scene take the same channel. The same lights take the same channels on every machine.
class ShadowChannels final {
  public:
    static constexpr std::size_t kChannels = 4;

    // The lights of one node, which share a channel, by the name of that node.
    struct Light {
        std::size_t node = 0;
        std::string name{};
        std::vector<lighting3d::Light3D> lights{};
        std::size_t channel = 0;
    };

    ShadowChannels() = delete;

    // Gives each light its channel. Throws `std::invalid_argument` with a sentence that names the lights of the file when more of them reach one place than a mask holds.
    static void assign(std::span<Light> lights, std::string_view file);

  private:
    static constexpr std::size_t kNone = kChannels;

    // A sphere around everything that a light reaches, or everything for a light from far away.
    struct Bounds {
        math::Vec3 center{};
        float radius = 0.0F;
        bool everywhere = false;
    };

    [[nodiscard]] static Bounds getBounds(const lighting3d::Light3D& light);
    [[nodiscard]] static bool overlap(const Light& one, const Light& other);
};

} // namespace haylen::tools::model
