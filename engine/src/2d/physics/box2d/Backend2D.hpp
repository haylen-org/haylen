#pragma once

#include <memory>
#include <string_view>

#include "haylen/2d/physics/Backend2D.hpp"

namespace haylen::physics2d::box2d {

// The built-in backend of 2D physics, which simulates worlds with Box2D. This header holds nothing of Box2D, so the rest of the engine reaches the backend without the headers of Box2D.
class Backend2D final : public physics2d::Backend2D {
  public:
    static constexpr std::string_view kName = "box2d";

    [[nodiscard]] std::string_view getName() const noexcept override {
        return kName;
    }
    [[nodiscard]] std::unique_ptr<physics2d::Simulation2D> createSimulation(const WorldSettings2D& settings, core::JobSystem* jobs) override;
};

} // namespace haylen::physics2d::box2d
