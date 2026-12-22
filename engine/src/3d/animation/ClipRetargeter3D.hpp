#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/BoneMap3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Humanoid3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// Moves a clip from one humanoid skeleton to another for `Clip3D::retargeted`: it checks once that the maps cover what the clip moves, then poses the skeleton of the clip at each key and turns each bone of the other skeleton as its bone of the profile turns in the space of the body.
class ClipRetargeter3D final {
  public:
    ClipRetargeter3D(const Clip3D& retargetedClip, const BoneMap3D& sourceMap, const BoneMap3D& targetMap, const Clip3D::Retargeting& options);

    [[nodiscard]] Clip3D retarget() const;

  private:
    enum class Part : std::uint8_t {
        Position,
        Rotation,
        Scale,
    };

    // A track of the clip that moves a bone of the skeleton of the clip.
    struct Binding {
        std::size_t track = 0;
        std::size_t bone = 0;
        Part part = Part::Position;
    };

    // The direction that a bone of the profile points along while the body stands as the profile does, in the space of the body with x to its left, y up and z ahead, and the bones of the profile that it points to, of which the first that both maps give counts.
    struct Aim {
        std::optional<math::Vec3> direction{};
        std::array<std::optional<Humanoid3D::Bone>, 4> toward{};
    };

    // The rest pose of a skeleton in its own space, the turn of the space of its body and the height of its hips over its feet.
    struct Body {
        std::vector<math::Transform3D> rest{};
        math::Quat frame{};
        float height = 0.0F;
    };

    // A bone of the target that a bone of the source drives, with the turn that follows the turn of the bone of the source in the space of the skeleton, and the scale track of the source that it follows.
    struct Driven {
        std::size_t bone = 0;
        std::size_t source = 0;
        math::Quat after{};
        bool hips = false;
        std::optional<std::size_t> scale{};
    };

    [[nodiscard]] static Aim getAim(Humanoid3D::Bone humanoid) noexcept;
    [[nodiscard]] static std::optional<Part> findPart(std::string_view property) noexcept;
    [[nodiscard]] static Body measure(const BoneMap3D& map);
    [[nodiscard]] static math::Vec3 getPlace(const BoneMap3D& map, const Body& body, Humanoid3D::Bone humanoid);
    static void place(const Skeleton3D& skeleton, std::span<const math::Transform3D> local, std::span<math::Transform3D> model);

    void bind(std::span<const std::string> ignoredBones);
    void drive();
    [[nodiscard]] math::Quat correct(const BoneMap3D& map, const Body& body, Humanoid3D::Bone humanoid) const;
    [[nodiscard]] bool isAboveHips(std::size_t bone) const noexcept;
    [[nodiscard]] std::vector<float> getTimes() const;
    void sample(float time, std::span<math::Transform3D> local, std::span<std::size_t> cursors, std::span<float> values) const;

    const Clip3D& clip;
    const BoneMap3D& from;
    const BoneMap3D& to;
    float framesPerSecond = 30.0F;
    std::vector<bool> ignored;
    std::vector<Binding> bindings;
    std::vector<std::size_t> kept;
    Body source;
    Body target;
    math::Quat before{};
    float ratio = 1.0F;
    std::vector<Driven> driven;
};

} // namespace haylen::animation3d
