#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Renderer/DebugRendererSimple.h>

#include <string_view>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::physics3d::jolt {

// The debug renderer of Jolt, which Jolt allows once in a process, and which hands the lines and labels that Jolt draws to the debug drawing of a view of 3D during a draw. It is made the first time a world draws and never destroyed, since Jolt keeps it as its renderer until the process ends.
class DebugRenderer3D final : public JPH::DebugRendererSimple {
  public:
    // The renderer of the process, made on its first use on the frame thread.
    [[nodiscard]] static DebugRenderer3D& get();

    // Hands what Jolt draws to the target until `end`.
    void begin(const debug::DebugDrawClient& target) noexcept {
        drawing = &target;
    }
    void end() noexcept {
        drawing = nullptr;
    }

    void DrawLine(JPH::RVec3Arg from, JPH::RVec3Arg to, JPH::ColorArg color) noexcept override;
    void DrawText3D(JPH::RVec3Arg position, const std::string_view& text, JPH::ColorArg color, float height) noexcept override;

  private:
    // Lines of the shapes draw thin, and labels in the size of the labels of the debug drawings.
    static constexpr float kThickness = 1.5F;
    static constexpr float kLabelSize = 13.0F;

    DebugRenderer3D() = default;

    [[nodiscard]] static math::Color toColor(JPH::ColorArg color) noexcept;

    const debug::DebugDrawClient* drawing = nullptr;
};

} // namespace haylen::physics3d::jolt
