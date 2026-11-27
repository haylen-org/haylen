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
#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// The `boneAttachment` component type of 3D nodes. In the late phase, after the animators moved their poses, each attachment places its node where a bone of the pose of the nearest animator above it stands, moved and turned by its offset in the space of the bone, so a sword follows a hand or a hat follows a head.
class BoneAttachmentComponent3D final : public nodes3d::ComponentType3D {
  public:
    class Pool final : public nodes3d::ComponentPool3D {
      public:
        Pool(std::shared_ptr<const AnimatorComponent3D> animatorType, nodes3d::NodeTree3D& owner) noexcept;

        void add(const nodes3d::Node3D& node, const core::Json& options) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Json get(std::size_t index, std::string_view property) const override;
        void set(std::size_t index, std::string_view property, const core::Json& value) override;
        [[nodiscard]] core::Json save(std::size_t index) const override;
        void run(Phase phase, const Batch& batch) override;

      private:
        // One attachment: the bone it follows by name and its offset, with the bone it found in the last skeleton it followed, and whether it already told that it finds no bone.
        struct Attachment {
            std::string bone{};
            math::Vec3 offsetPosition{};
            math::Quat offsetRotation{};
            std::shared_ptr<const Skeleton3D> skeleton{};
            std::optional<std::size_t> index{};
            bool warned = false;
        };

        static void write(Attachment& attachment, std::string_view property, const core::Json& value);
        [[nodiscard]] static core::Json read(const Attachment& attachment, std::string_view property);
        [[nodiscard]] static math::Vec3 readVector(const core::Json& value);
        [[nodiscard]] static math::Quat readRotation(const core::Json& value);
        [[nodiscard]] static std::string unknown(std::string_view property);

        // Places the node at its bone, or tells once that no animator above it holds the bone and leaves the node where it is.
        void follow(Attachment& attachment, nodes3d::Node3D node);

        std::shared_ptr<const AnimatorComponent3D> animators;
        nodes3d::NodeTree3D& tree;
        std::vector<Attachment> attachments;
    };

    explicit BoneAttachmentComponent3D(std::shared_ptr<const AnimatorComponent3D> animatorType);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "boneAttachment";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const Property> getProperties() const noexcept override {
        return properties;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

  private:
    static constexpr std::array<Phase, 1> kPhases{Phase::LateUpdate};

    std::array<Property, 3> properties;
    std::shared_ptr<const AnimatorComponent3D> animators;
};

} // namespace haylen::animation3d
