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
#include "haylen/3d/nodes/Inheritance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::animation3d {

// The `boneAttachment3d` component type of 3D nodes. In the late phase, after the animators moved their poses, each attachment places its node where a bone of the pose of an animator stands, the nearest one above it or that of a node it names, moved and turned by its offset in the space of the bone, so a sword follows a hand or a hat follows a head.
class BoneAttachmentComponent3D final : public nodes::ComponentType {
  public:
    // One attachment, which is the values of its component: the node of the animator by its path, or the nearest one above for an empty text, the bone it follows by name, its offset in the space of the bone and the parts of the transform of the bone it takes, with the node it found and the text that found it, the bone it found in the last skeleton it followed, and whether it already told that it finds no bone.
    struct Attachment {
        std::string target{};
        std::string bone{};
        math::Vec3 offsetPosition{};
        math::Quat offsetRotation{};
        nodes3d::Inheritance3D parts{};
        nodes3d::Node3D holder{};
        std::string found{};
        std::shared_ptr<const Skeleton3D> skeleton{};
        std::optional<std::size_t> index{};
        bool warned = false;

        static void describe(core::TypeBuilder<Attachment>& type);
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const BoneAttachmentComponent3D& attachmentType, nodes::NodeTree& owner) noexcept;

        [[nodiscard]] std::size_t size() const noexcept override {
            return attachments.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &attachments[index];
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &attachments[index];
        }

        // Checks the offset, keeps the rotation normalized and looks for the bone again. Throws `std::invalid_argument` for an offset that is not finite and a rotation without a length.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

      private:
        // Places the node at its bone, or tells once that no animator holds the bone and leaves the node where it is.
        void follow(Attachment& attachment, const nodes3d::Node3D& node);

        // Finds the node of the animator that the attachment follows, or an invalid node.
        [[nodiscard]] nodes3d::Node3D findHolder(Attachment& attachment, const nodes3d::Node3D& node) const;

        std::shared_ptr<const AnimatorComponent3D> animators;
        nodes::NodeTree& tree;
        std::vector<Attachment> attachments;
    };

    // Registers the values of an attachment in the types of the engine.
    BoneAttachmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const AnimatorComponent3D> animatorType);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "boneAttachment3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::LateUpdate};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<const AnimatorComponent3D> animators;
};

} // namespace haylen::animation3d
