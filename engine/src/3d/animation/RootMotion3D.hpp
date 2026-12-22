#pragma once

#include <cstddef>
#include <optional>
#include <span>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// The motion of the root bone of an animator, measured in the space of the skeleton, which the animator takes out of its pose and hands its node or the app. The move across the ground and the turn around up of each update are measured from the heading the bone had before it, so a clip that turns as it walks carries its node along the curve it walks. The bones above the root bone count at their rest, under a scale that is the same on every axis.
class RootMotion3D final {
  public:
    // Where the root bone of a clip stands.
    struct Sample {
        math::Vec3 position{};
        math::Quat rotation{};
    };

    // The tracks of the root bone in the values of the player of one clip, its place at the start and at the end of the clip, and its place before the update that the animator measures.
    struct Binding {
        std::optional<std::size_t> position{};
        std::optional<std::size_t> rotation{};
        Sample start{};
        Sample end{};
        Sample before{};
    };

    // A motion in the space of the skeleton: a move, and a turn around up in radians that follows it.
    struct Step {
        math::Vec3 position{};
        float turn = 0.0F;
    };

    // Measures the motion of the bone of the index, the bone that the root motion names.
    RootMotion3D(const Skeleton3D& skeleton, std::size_t rootBone, const Animator3D::RootMotion& rootMotion);

    [[nodiscard]] const Animator3D::RootMotion& getSettings() const noexcept {
        return settings;
    }
    [[nodiscard]] std::size_t getBone() const noexcept {
        return bone;
    }

    // Finds the tracks of the root bone in the clip and its place at both ends, which allocates nothing.
    void bind(const Clip3D& clip, Binding& binding) const;

    // Keeps where the root bone of the player stands before an update.
    void capture(Binding& binding, const ClipPlayer3D& player) const;

    // The motion of the root bone of the player since `capture`, through every end that a clip that loops wrapped past.
    [[nodiscard]] Step measure(const Binding& binding, const ClipPlayer3D& player) const;

    // Takes the motion out of the root bone of a pose: its move across the ground, or every move with `vertical`, and its turn around up with `rotation`.
    void pin(math::Transform3D& local) const;

    // The step that follows `first` with `second`, whose move turns by the turn of the first.
    [[nodiscard]] static Step compose(const Step& first, const Step& second) noexcept;

    // Moves `from` toward `to` by a share from 0 to 1, as the pose blends the clips.
    [[nodiscard]] static Step mix(const Step& from, const Step& to, float share) noexcept;

  private:
    [[nodiscard]] Sample read(const Binding& binding, std::span<const float> values) const noexcept;
    [[nodiscard]] Step segment(const Sample& from, const Sample& to) const noexcept;

    // The heading of the bone around up, zero at its rest.
    [[nodiscard]] float headingOf(const math::Quat& rotation) const noexcept;

    // The step of `count` whole passes of the clip, each turning the next by its turn, in one sum.
    [[nodiscard]] static Step repeat(const Step& pass, double count) noexcept;

    Animator3D::RootMotion settings;
    std::size_t bone = 0;
    math::Transform3D rest{};

    // The rest of the bones above the root bone in the space of the skeleton, the vector of the bone that points forward at rest, and up in the space of its parent.
    math::Transform3D parent{};
    math::Vec3 heading{};
    math::Vec3 up{};
};

} // namespace haylen::animation3d
