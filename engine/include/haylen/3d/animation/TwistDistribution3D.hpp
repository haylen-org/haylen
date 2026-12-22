#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `twistDistribution`: spreads the twist of a source bone over the bones that twist with it, such as the twist of a hand over the twist bones of the forearm, so the skin of the forearm turns along its length instead of folding at the wrist. The twist is the turn of the source around the direction from its parent to it, measured from its rest pose, and each twist bone turns by its share of it around its own length.
class TwistDistribution3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        std::string source{};
        std::vector<std::string> bones{};

        // The share of the twist of each bone, in the order of the bones, which runs evenly from the first bone to the source when empty, as 1/3 and 2/3 for two bones.
        std::vector<float> shares{};

        // Whether the source gives up the twist that the bones take, as a hand that keeps only the share of its own.
        bool unwindSource = false;
    };

    // Throws `std::invalid_argument` for no bones, shares of another count than the bones and a share that is not finite.
    explicit TwistDistribution3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `source`, `bones`, `shares` and `unwindSource` of a description.
    [[nodiscard]] static std::shared_ptr<TwistDistribution3D> read(const core::JsonReader& description);

  private:
    // A bone that turns with its share and the axis of its length in its own space.
    struct Twisted {
        std::size_t bone = 0;
        float share = 0.0F;
        math::Vec3 axis{};
    };

    // The direction of the length of a bone in its own space, from its parent toward it in the rest pose.
    [[nodiscard]] static math::Vec3 lengthAxis(const Skeleton3D& skeleton, std::size_t bone);

    Settings settings;
    std::size_t source = 0;
    math::Vec3 sourceAxis{};
    std::vector<Twisted> twisted;
};

} // namespace haylen::animation3d
