#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// The `boneAttachment` component type of 3D nodes. In the late phase, after the animators moved their poses, each attachment places its node where a bone of the pose of the nearest animator above it stands, moved and turned by its offset in the space of the bone, so a sword follows a hand or a hat follows a head.
class BoneAttachmentComponent3D final : public nodes3d::ComponentType3D {
  public:
    // An attachment as its properties set it: the bone it follows by name and its offset in the space of the bone.
    struct Settings {
        std::string bone{};
        math::Vec3 offsetPosition{};
        math::Quat offsetRotation = math::Quat::identity();

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool final : public nodes3d::ComponentPool3D {
      public:
        Pool(const BoneAttachmentComponent3D& componentType, nodes3d::NodeTree3D& owner) noexcept;

        void add(const nodes3d::Node3D& node, std::span<const Value> values) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Variant get(std::size_t index, const core::TypeDescriptor::Property& property) const override;
        void set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) override;
        void run(Phase phase, const Batch& batch) override;

      private:
        // One attachment: its settings, with the bone it found in the last skeleton it followed, and whether it already told that it finds no bone.
        struct Attachment {
            Settings settings{};
            std::shared_ptr<const Skeleton3D> skeleton{};
            std::optional<std::size_t> index{};
            bool warned = false;
        };

        // Writes a value into the settings, with a rotation of any length turned into a rotation of length one.
        void write(Settings& settings, const core::TypeDescriptor::Property& property, const core::Variant& value) const;

        // Places the node at its bone, or tells once that no animator above it holds the bone and leaves the node where it is.
        void follow(Attachment& attachment, nodes3d::Node3D node);

        std::shared_ptr<const AnimatorComponent3D> animators;
        nodes3d::NodeTree3D& tree;
        std::vector<Attachment> attachments;
    };

    BoneAttachmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const AnimatorComponent3D> animatorType);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "boneAttachment";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

  private:
    static constexpr std::array<Phase, 1> kPhases{Phase::LateUpdate};

    std::shared_ptr<const AnimatorComponent3D> animators;
};

} // namespace haylen::animation3d
