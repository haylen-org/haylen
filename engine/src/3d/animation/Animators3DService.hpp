#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "animation/AnimatorsService.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Animators3DClient.hpp"
#include "haylen/3d/animation/Animators3DProvider.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/3d/animation/Skeletons3DClient.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

class Animation3DPlugin;

// The types of the animators of 3D.
struct AnimatorTypes3D {
    using Provider = Animators3DProvider;
    using Client = Animators3DClient;
    using Animator = Animator3D;
    using Skeleton = Skeleton3D;
    using Skeletons = Skeletons3DClient;
    using Modifier = SkeletonModifier3D;
    using Registry = SkeletonModifiers3D;
};

// The provider of `haylen.animation3d.Animators3D`, through which plugins reach the skeletons, the clips, the layers, the modifiers, the root motion, the poses and the events of the animators of the 3D nodes.
class Animators3DService final : public animation::AnimatorsService<AnimatorTypes3D> {
  public:
    explicit Animators3DService(Animation3DPlugin& owner) noexcept : plugin(owner) {}

    void addClip(std::uint64_t tree, std::uint64_t node, HaylenHandle clip) override;
    void removeClip(std::uint64_t tree, std::uint64_t node, std::string_view name) override;
    void crossfade(std::uint64_t tree, std::uint64_t node, std::string_view clip, const Animators3DClient::Crossfade& options) override;
    void fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) override;
    void setRootMotion(std::uint64_t tree, std::uint64_t node, const Animators3DClient::RootMotion& motion) override;
    [[nodiscard]] Animators3DClient::RootDelta getRootDelta(std::uint64_t tree, std::uint64_t node) override;
    void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) override;
    void readPose(std::uint64_t tree, std::uint64_t node, Animators3DClient::PoseSpace space, varn_dataview* values) override;
    [[nodiscard]] HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, HaylenOwner owner) override;

  private:
    using BoneFloats = std::span<float, Pose3D::kTransformFloats>;

    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAnimatorType() const override;
    [[nodiscard]] SkeletonModifier3D::Target findTarget(std::uint64_t tree, const Animators3DClient::ModifierOptions& options) const override;
    [[nodiscard]] SkeletonModifiers3D& getKinds() const override;

    // The floats of a bone in the layout of `Pose3D::readTransforms`.
    [[nodiscard]] static BoneFloats at(std::span<float> floats, std::size_t bone);
    [[nodiscard]] static math::Transform3D read(BoneFloats floats) noexcept;
    static void write(BoneFloats floats, const math::Transform3D& transform) noexcept;

    Animation3DPlugin& plugin;
};

} // namespace haylen::animation3d
