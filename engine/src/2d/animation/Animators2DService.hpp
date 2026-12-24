#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

#include "animation/AnimatorsService.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/2d/animation/Animators2DProvider.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/2d/animation/SkeletonModifiers2D.hpp"
#include "haylen/2d/animation/Skeletons2DClient.hpp"

namespace haylen::animation2d {

class Animation2DPlugin;

// The types of the animators of 2D.
struct AnimatorTypes2D {
    using Provider = Animators2DProvider;
    using Client = Animators2DClient;
    using Animator = Animator2D;
    using Skeleton = Skeleton2D;
    using Skeletons = Skeletons2DClient;
    using Modifier = SkeletonModifier2D;
    using Registry = SkeletonModifiers2D;
};

// The provider of `haylen.animation2d.Animators2D`, through which plugins reach the layers, the modifiers, the poses and the events of the animators of the 2D nodes.
class Animators2DService final : public animation::AnimatorsService<AnimatorTypes2D> {
  public:
    explicit Animators2DService(Animation2DPlugin& owner) noexcept : plugin(owner) {}

    void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) override;
    void readPose(std::uint64_t tree, std::uint64_t node, Animators2DClient::PoseSpace space, varn_dataview* values) override;
    [[nodiscard]] HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, std::string_view layer, HaylenOwner owner) override;

  private:
    // The floats of a bone that `readPose` writes.
    static constexpr std::size_t kBoneFloats = 5;

    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAnimatorType() const override;
    [[nodiscard]] SkeletonModifier2D::Target findTarget(std::uint64_t tree, const Animators2DClient::ModifierOptions& options) const override;
    [[nodiscard]] SkeletonModifiers2D& getKinds() const override;

    Animation2DPlugin& plugin;
};

} // namespace haylen::animation2d
