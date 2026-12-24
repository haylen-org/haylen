#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/physics/Backend3D.hpp"

namespace haylen::physics3d::jolt {

// The built-in backend of 3D physics, which simulates worlds with Jolt Physics. This header holds nothing of Jolt, so the rest of the engine reaches the backend without the headers of Jolt.
class Backend3D final : public physics3d::Backend3D {
  public:
    static constexpr std::string_view kName = "jolt";

    [[nodiscard]] std::string_view getName() const noexcept override {
        return kName;
    }
    [[nodiscard]] std::unique_ptr<physics3d::Simulation3D> createSimulation(const WorldSettings3D& settings, core::JobSystem* jobs) override;

  protected:
    [[nodiscard]] std::shared_ptr<const physics3d::CollisionShape3D> buildShape(const physics3d::CollisionShape3D::Settings& settings) const override;
    [[nodiscard]] std::shared_ptr<const physics3d::SoftBodyShape3D> buildSoftBodyShape(const physics3d::SoftBodyShape3D::Settings& settings) const override;
};

} // namespace haylen::physics3d::jolt
