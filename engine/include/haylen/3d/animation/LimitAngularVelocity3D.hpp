#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `limitAngularVelocity`: lets the local rotation of each of its bones turn at most at a speed in radians per second, so a head that a look at snaps toward a new target, or a clip that jumps, turns there smoothly. It keeps the rotations it left between updates, which the snapshots of the animator keep too.
class LimitAngularVelocity3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        std::vector<std::string> bones{};
        float maxSpeed = math::Math::kTau;
    };

    // Throws `std::invalid_argument` for no bones and a speed that is not a finite number above zero.
    explicit LimitAngularVelocity3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Whether a bone still catches up with its rotation.
    [[nodiscard]] bool isMoving() const override {
        return catching;
    }
    void reset() override;
    void save(std::vector<float>& values) const override;
    void restore(std::span<const float> values) override;

    // Reads the keys `bones` and `maxSpeed` of a description.
    [[nodiscard]] static std::shared_ptr<LimitAngularVelocity3D> read(const core::JsonReader& description);

  private:
    Settings settings;
    std::vector<std::size_t> bones;

    // The rotations of the last update, which the first update after a bind or a reset takes from the pose as it is.
    std::vector<math::Quat> rotations;
    bool started = false;
    bool catching = false;
};

} // namespace haylen::animation3d
