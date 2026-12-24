#pragma once

#include <memory>
#include <span>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"

namespace haylen::animation2d {

class ModifierPose2D;
class ModifierStack2D;
class Skeleton2D;

// A step of procedural animation that moves the bones of the pose of an animator after its clips, its layers and the constraints of its skeleton wrote it, such as a cape that swings, a tail that follows or the pose of a motion capture. An animator runs its modifiers in the order it added them, each over the pose that the ones before it left, and mixes what each one wrote with the pose before it by the weight of the modifier. A modifier names its bones, which `bind` finds in the skeleton of the animator, and may reach a target, which a node of the tree places at every update or which the app moves itself. Plugins and apps add modifiers of their own by deriving from it, and the kinds of `SkeletonModifiers2D` make them from a description.
class SkeletonModifier2D {
  public:
    // Where a modifier reaches, looks or copies from: the node, followed at every update while it lives, or else the place in the world.
    struct Target {
        nodes2d::Node2D node{};
        nodes2d::NodePlacement2D transform{};
    };

    SkeletonModifier2D() = default;
    virtual ~SkeletonModifier2D() = default;

    SkeletonModifier2D(const SkeletonModifier2D&) = delete;
    SkeletonModifier2D& operator=(const SkeletonModifier2D&) = delete;

    // Finds the bones that the modifier names in the skeleton, which the animator calls as it takes the modifier and whenever its skeleton changes. Throws `std::invalid_argument` with a sentence that names a bone the skeleton lacks or bones that do not make what the modifier needs, such as a chain.
    virtual void bind(const Skeleton2D& skeleton) = 0;

    // Moves the bones of the pose for one update, on the frame thread.
    virtual void apply(ModifierPose2D& pose) = 0;

    // Whether the modifier still moves the pose without a change of the clips or of its target, as a cape that swings on, so an app that redraws on change draws its next frame.
    [[nodiscard]] virtual bool isMoving() const {
        return false;
    }

    // Forgets what the modifier kept from the updates before, so the next update starts from the pose as it is, as after a character jumps to another place. The animator calls it too before the first update once its node was off, or scaled to nothing, and is back.
    virtual void reset() {}

    // Copies what the modifier keeps between updates into the values, which the snapshots of the animator keep, and takes it back. Throws `std::invalid_argument` for values that a modifier of other bones saved.
    virtual void save(std::vector<float>& values) const;
    virtual void restore(std::span<const float> values);

    [[nodiscard]] const Target& getTarget() const noexcept {
        return target;
    }

    // Throws `std::invalid_argument` for a place that is not finite.
    void setTarget(Target value);

  private:
    friend class ModifierStack2D;

    Target target;

    // The modifiers of the animator that holds this one, which end with that animator.
    std::weak_ptr<const void> holder;
};

} // namespace haylen::animation2d
