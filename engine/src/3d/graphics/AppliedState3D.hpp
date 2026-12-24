#pragma once

#include <cstdint>
#include <limits>
#include <optional>

#include "3d/graphics/MaskInk3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// What the draws of a pass applied last, so each draw applies only what changed.
struct AppliedState3D {
    // What an instance takes from the lights and the decals of a view: those of its layers, and the shadows of the lights unless it receives none.
    struct Receiver {
        std::uint32_t layers;
        bool shadows;

        [[nodiscard]] bool operator==(const Receiver&) const noexcept = default;
    };

    // The layers of an instance that takes every decal, and of a decal that every instance takes.
    static constexpr std::uint32_t kEveryLayer = std::numeric_limits<std::uint32_t>::max();

    gpu::Device::Pipeline pipeline{};
    gpu::Device::Bindings bindings{};
    const Material3D* material = nullptr;
    std::uint32_t version = 0;
    MaskInk3D ink{};
    Receiver receiver{kEveryLayer, true};
    std::int8_t fade = 0;
    std::uint32_t clips = 0;
    std::optional<std::uint8_t> stencilReference{};
};

} // namespace haylen::graphics3d
