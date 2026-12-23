#pragma once

#include <memory>
#include <string_view>

#include "haylen/2d/physics/Backend2D.hpp"

namespace haylen::physics2d::box2d {

// The built-in backend of 2D physics, which simulates worlds with Box2D. This header holds nothing of Box2D, so the rest of the engine reaches the backend without the headers of Box2D.
class Backend2D final : public physics2d::Backend2D {
  public:
    static constexpr std::string_view kName = "box2d";

    // A world of more than one thread steps on its threads only while this many bodies are awake, because below it waking the workers costs more than they save.
    static constexpr int kParallelBodies = 1000;

    // Makes the worlds of the backend use their threads from `bodies` awake bodies on, so a benchmark finds the count from which they pay.
    explicit Backend2D(int bodies = kParallelBodies) noexcept : parallelBodies(bodies) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return kName;
    }
    [[nodiscard]] std::unique_ptr<physics2d::Simulation2D> createSimulation(const WorldSettings2D& settings, core::JobSystem* jobs) override;

  private:
    int parallelBodies;
};

} // namespace haylen::physics2d::box2d
