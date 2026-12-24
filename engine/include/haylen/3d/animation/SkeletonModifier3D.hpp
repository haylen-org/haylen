#pragma once

#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

class AnimatorComponent3D;
class ModifierPose3D;
class Skeleton3D;

// A step of procedural animation that moves the bones of the pose of an animator after its clips wrote it, such as a solver of inverse kinematics, a look at a target or a constraint. An animator runs its modifiers in the order it added them, each over the pose that the ones before it left, and mixes what each one wrote with the pose before it by the weight of the modifier. A modifier names its bones, which `bind` finds in the skeleton of the animator, and many modifiers reach a target, which a node of the tree places at every update or which the app moves itself. Plugins and apps add modifiers of their own by deriving from it, and the kinds of `SkeletonModifiers3D` make them from a description.
class SkeletonModifier3D {
  public:
    // Where a modifier reaches, looks or copies from: the node, followed at every update while it lives, or else the transform in the world.
    struct Target {
        nodes3d::Node3D node{};
        math::Transform3D transform{};
    };

    SkeletonModifier3D() = default;
    virtual ~SkeletonModifier3D() = default;

    SkeletonModifier3D(const SkeletonModifier3D&) = delete;
    SkeletonModifier3D& operator=(const SkeletonModifier3D&) = delete;

    // Finds the bones that the modifier names in the skeleton, which the animator calls as it takes the modifier and whenever its skeleton changes. Throws `std::invalid_argument` with a sentence that names a bone the skeleton lacks or bones that do not make what the modifier needs, such as a chain.
    virtual void bind(const Skeleton3D& skeleton) = 0;

    // Moves the bones of the pose for one update, on the frame thread.
    virtual void apply(ModifierPose3D& pose) = 0;

    // Whether the modifier still moves the pose without a change of the clips or of its target, as a spring that swings on, so an app that redraws on change draws its next frame.
    [[nodiscard]] virtual bool isMoving() const {
        return false;
    }

    // Forgets what the modifier kept from the updates before, so the next update starts from the pose as it is, as after a character jumps to another place. The animator calls it too before the first update once its node was off, or scaled to nothing, and is back.
    virtual void reset() {}

    // Copies what the modifier keeps between updates into the values, which the snapshots of the animator keep, and takes it back. Throws `std::invalid_argument` for values that a modifier of other bones saved.
    virtual void save(std::vector<float>& values) const;
    virtual void restore(std::span<const float> values);

    // Takes the offset that the origin of the tree moved by from the places in the world that the modifier keeps, which the animator does with every move. The base moves the transform of the target, so a modifier that keeps places of its own calls it too.
    virtual void shiftOrigin(const math::DVec3& offset);

    [[nodiscard]] const Target& getTarget() const noexcept {
        return target;
    }
    void setTarget(Target value);

  private:
    friend class Animator3D;
    friend class AnimatorComponent3D;

    Target target;

    // The modifiers of the animator that holds this one, which end with that animator.
    std::weak_ptr<const void> holder;
};

} // namespace haylen::animation3d
