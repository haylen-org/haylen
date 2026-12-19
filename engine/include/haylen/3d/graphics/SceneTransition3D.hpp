#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// The scene transitions of 3D, which read how far the surfaces of the scenes lie from their cameras as well as their colors. The 3D views that draw the scenes into the images of a change fill their depth, so the incoming scene takes the screen surface by surface by its distance, from the nearest surfaces to the farthest and the sky. Each one shows both scenes throughout, and a scene without a 3D view lies beyond every surface.
class SceneTransition3D final : public core::TransitionEffect {
  public:
    enum class Kind : std::uint8_t {
        // The incoming scene comes in from its nearest surfaces to its farthest ones through a soft edge.
        DepthBlend,
        // A front sweeps through the depth of the incoming scene, from the nearest surfaces to the farthest, with a glowing edge in the color of the transition.
        DepthWipe,
        // The pixels of the incoming scene come in in random order, the nearest surfaces first.
        DepthDissolve,
    };

    // An effect of the kind that passes through the color of the options, with images whose depth takes the format of the 3D renderer, or no depth on a device that samples no depth image of that format.
    SceneTransition3D(Kind value, const Options& look, std::optional<gpu::Device::PixelFormat> depth) noexcept : kind(value), options(look), depthFormat(depth) {}

    [[nodiscard]] float getSwitchProgress() const noexcept override;
    [[nodiscard]] float getExitProgress() const noexcept override;
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getDepthFormat() const noexcept override;

    // Draws through the 3D renderer of the engine.
    void render(core::Engine& engine, const Frames& frames, float progress) override;

    [[nodiscard]] Kind getKind() const noexcept {
        return kind;
    }

  private:
    Kind kind;
    Options options;
    std::optional<gpu::Device::PixelFormat> depthFormat;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::SceneTransition3D::Kind> : EnumTable<haylen::graphics3d::SceneTransition3D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{
        {"depthBlend", Value::DepthBlend},
        {"depthWipe", Value::DepthWipe},
        {"depthDissolve", Value::DepthDissolve},
    }};
};

} // namespace haylen::core
