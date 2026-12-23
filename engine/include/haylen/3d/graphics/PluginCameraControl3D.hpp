#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// A camera control of a kind that a plugin adds to `haylen.graphics3d.CameraControls3D`, which `Graphics3DPlugin::createCameraControl` makes by the name of the kind. It leaves the camera as it is once the plugin removed its kind.
class PluginCameraControl3D final : public CameraControl3D {
  public:
    // Asks the kind for a control of the camera with the settings of the app, a JSON object. Throws `core::ContractError` for settings that the kind refuses.
    PluginCameraControl3D(CameraControl3DClient client, core::Lifetime added, const Camera3D& camera, const std::string& settings);
    ~PluginCameraControl3D() override;

    void attach(const Camera3D& camera) override;
    void update(Camera3D& camera, const Input& input, float deltaTime) override;
    void shiftOrigin(const math::DVec3& offset) override;

    // The point that the control looks at or follows, or nothing. What the kind does with it is its own choice.
    [[nodiscard]] std::optional<math::Vec3> getTarget() const noexcept {
        return target;
    }
    void setTarget(std::optional<math::Vec3> value) noexcept {
        target = value;
    }

  private:
    [[nodiscard]] static CameraControl3DClient::Pose getPose(const Camera3D& camera) noexcept;

    CameraControl3DClient kind;
    core::Lifetime lifetime;
    std::uint64_t control = 0;
    std::optional<math::Vec3> target;
};

} // namespace haylen::graphics3d
