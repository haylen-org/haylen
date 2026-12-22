#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/animation/JointLimit3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `limitRotation`: keeps the joints of bones within their limits, each measured from its rest pose around the direction toward its first child, after the clips and the modifiers before it, so no pose bends an elbow backward.
class LimitRotation3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        std::map<std::string, JointLimit3D, std::less<>> bones{};
    };

    // Throws `std::invalid_argument` for no bones.
    explicit LimitRotation3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the key `bones`, an object of limits by the names of bones, of a description.
    [[nodiscard]] static std::shared_ptr<LimitRotation3D> read(const core::JsonReader& description);

  private:
    struct Joint {
        std::size_t bone = 0;
        JointLimit3D limit{};
        math::Quat rest{};
    };

    Settings settings;
    std::vector<Joint> joints;
};

} // namespace haylen::animation3d
