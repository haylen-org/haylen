#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `copyTransform`: gives a bone the position, the rotation or the scale in the space of the skeleton of another bone, or of the target without a source bone, such as a weapon bone that follows the hand that holds it or a bone that follows a prop.
class CopyTransform3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        std::string bone{};

        // The bone to copy from, or the target when empty.
        std::string source{};
        bool position = true;
        bool rotation = true;
        bool scale = false;
    };

    explicit CopyTransform3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `bone`, `source`, `position`, `rotation` and `scale` of a description.
    [[nodiscard]] static std::shared_ptr<CopyTransform3D> read(const core::JsonReader& description);

  private:
    Settings settings;
    std::size_t bone = 0;
    std::optional<std::size_t> source;
};

} // namespace haylen::animation3d
