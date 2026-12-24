#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "3d/graphics/ClipGroupComponent3D.hpp"
#include "3d/graphics/LodGroupComponent3D.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `mesh3d` component type of 3D nodes: an instance of a mesh with its materials in the render world of the world of its tree, at the world transform of its node. The type runs in no phase of the nodes: before each frame draws, `sync` places only the instances of the nodes whose world state changed since, so a tree at rest costs nothing however many meshes it holds, besides the skinned meshes, which take the pose of the animator that bends them in every frame, and the meshes with morph targets, which take the weights that the tracks of weights of the animator above them mix in every frame. It places its instances for the pick of the debug tools as the transforms of their nodes, which the app edits.
class MeshComponent3D final : public nodes::ComponentType, public Renderer3D::PickSource {
  public:
    // The values of an instance that a component sets, with the meanings of `RenderWorld3D::InstanceOptions`. An instance shows while its component is visible and its node is visible in the hierarchy.
    struct Settings {
        math::Color tint = math::Color::white();
        math::Vec4 customData{};
        math::Vec4 lightMapPlace = Copies3D::kWholeLightMap;
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool receivesShadows = true;
        bool shadowOnly = false;
        bool visible = true;
        float lodBias = 1.0F;

        // The level of detail of the nearest `lodGroup3d` component at its node or above it that shows the instance, which means nothing without one.
        std::uint32_t lodGroupLevel = 0;
        bool dualQuaternions = false;

        static void describe(core::TypeBuilder<Settings>& type);

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // One mesh: its node, its settings, the mesh and materials that `setMesh` gave it, or those of the cloud of splats that `setSplats` gave it, the skin that bends it, the morph weights it starts from, the attributes that its surface shaders read, the outline around it, the copies that draw it, each placed in the space of its node, and its instance in the render world of its tree.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
        std::optional<Splats3D> splats{};
        std::shared_ptr<const animation3d::Skin3D> skin{};
        std::vector<float> weights{};
        std::vector<math::Vec4> attributes{};
        std::optional<RenderWorld3D::Outline> outline{};
        std::optional<Copies3D> copies{};
        std::optional<MeshInstance3D> instance{};
        bool pending = false;
    };

    class Pool;

    // The render worlds of the trees, the pools that live and the nodes of the sprites, texts and panels that components show, which the type and every pool share, so a pool outlives the plugin that made its type.
    struct Attachments {
        struct Link {
            std::weak_ptr<nodes3d::NodeTree3D> tree;
            std::weak_ptr<RenderWorld3D> world;
        };

        std::vector<Link> links;
        std::vector<Pool*> pools;
        std::unordered_map<const RenderWorld3D::Part*, nodes3d::Node3D> parts;

        [[nodiscard]] std::shared_ptr<RenderWorld3D> find(const nodes3d::NodeTree3D& tree) const;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const MeshComponent3D& meshType, nodes3d::NodeTree3D& owner);
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Hands the settings to the instance of the component, with the errors of the setters of `RenderWorld3D`.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // Gives the component its mesh and materials, which its instance shows from the next `sync`. The morph weights that it starts from stay for a mesh with as many targets and go back to 0 for another one. Throws `std::invalid_argument` for an invalid mesh, no material or an invalid material.
        void setMesh(std::size_t index, Mesh3D mesh, std::vector<Material3D> materials);

        // Draws a cloud of gaussian splats with the component in place of its mesh, as `RenderWorld3D::setSplats` draws it, from the next `sync`. Throws `std::invalid_argument` for an invalid cloud and for a component with copies.
        void setSplats(std::size_t index, Splats3D splats);

        // Bends the mesh of the component by the pose of the nearest animator at or above its node whose skeleton is the skeleton of the skin, from the next `sync`, as `RenderWorld3D::setPose` bends an instance, or by none for a null skin. Throws `std::logic_error` when the app leaves out the plugin of 3D animation.
        void setSkin(std::size_t index, std::shared_ptr<const animation3d::Skin3D> skin);

        // Moves the mesh of the component by the weights of its morph targets, as `RenderWorld3D::setMorphWeights` moves an instance, or leaves them at 0 for no weights. Throws `std::invalid_argument` for weights of a mesh without morph targets, another count of weights than the targets of the mesh and weights that are not finite.
        void setMorphWeights(std::size_t index, std::span<const float> weights);

        // Gives the instance of the component its attributes, as `RenderWorld3D::setAttributes` does, and throws as it does.
        void setAttributes(std::size_t index, std::vector<math::Vec4> attributes);

        // Draws an outline that `RenderWorld3D::checkOutline` takes around the mesh of the component, or none. A component that draws a cloud of splats draws none, since its splats cover no surface whose edge the outline follows.
        void setOutline(std::size_t index, const std::optional<RenderWorld3D::Outline>& outline);

        // Draws the mesh of the component once for each copy in place of once at its node, or once at its node again for no copies. Throws as `Copies3D::check` does, and for a component that draws a cloud of splats.
        void setCopies(std::size_t index, std::optional<Copies3D> copies);

        // Follows the render world of the tree, adds the instances that wait, places those of the nodes that moved, poses the skinned ones and moves the morphed ones by the weights of the animator above them.
        void sync();

        // The node whose mesh shows as the instance of the world, or nothing when no node of the tree holds it.
        [[nodiscard]] std::optional<nodes3d::Node3D> findNode(const RenderWorld3D& world, MeshInstance3D instance) const;

        // The box in the world of the mesh of an entry, or nothing for an entry that shows none yet.
        [[nodiscard]] std::optional<math::Box3D> measure(const Entry& entry) const;

        // Draws the skeletons that bend the meshes of the pool, each pose once, while the pool shows in the world.
        void drawSkeletons(DebugDraw3D& draw, const RenderWorld3D& world, math::Color color) const;

        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

      private:
        void releaseAll();
        void release(Entry& entry);
        void build(Entry& entry);
        void show(const Entry& entry);
        void wait(std::size_t index);
        void pose(const Entry& entry);
        void morph(const Entry& entry);
        void batch(const Entry& entry);

        // Makes the instance a member of the nearest group of levels of detail and of the nearest clip group at its node or above it.
        void join(const Entry& entry);
        void followMorphs(std::size_t index);

        // Lets go of the weights that belong to a mesh with another count of targets.
        static void keepFittingWeights(Entry& entry);
        static void checkMorphWeights(const Mesh3D& mesh, std::span<const float> weights);

        // The nearest animator at or above the node, or nothing.
        [[nodiscard]] std::optional<animation3d::Animator3D> findAnimator(const nodes3d::Node3D& node) const;

        std::shared_ptr<const nodes::ComponentType> animators;
        std::shared_ptr<const LodGroupComponent3D> lodGroups;
        std::shared_ptr<const ClipGroupComponent3D> clipGroups;
        std::shared_ptr<Attachments> attachments;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
        std::unordered_map<std::uint32_t, std::size_t> bySlot;

        // The pose of the animator that bends an entry, or null while none holds a pose of its skeleton and for a mesh without joints.
        [[nodiscard]] const animation3d::Pose3D* findPose(const Entry& entry) const;

        // The index of the node of each instance in the world by the slot of the instance.
        std::unordered_map<std::uint32_t, std::uint32_t> nodeOfInstance;
        std::vector<std::size_t> pending;
        std::vector<std::size_t> skinned;
        std::vector<std::size_t> morphed;
        std::vector<std::uint32_t> moved;

        // How often the clip groups of the tree were made as the meshes last joined them.
        std::uint64_t clipBuilds = 0;
    };

    // Registers the values of a mesh in the types of the engine. The meshes join the groups of the types of groups, and the skinned ones follow the animators of the type of animators, which is null when the app leaves out the plugin of 3D animation.
    MeshComponent3D(core::TypeRegistry& types, std::shared_ptr<const LodGroupComponent3D> groupType, std::shared_ptr<const ClipGroupComponent3D> clipType, std::shared_ptr<const nodes::ComponentType> animatorType);

    // Attaches a tree to a render world, in place of the world it had, so the meshes of the tree show in that world. The attachment ends with the tree or with the world.
    void attach(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<RenderWorld3D>& world);
    [[nodiscard]] std::shared_ptr<RenderWorld3D> find(const nodes3d::NodeTree3D& tree) const;

    // The clip group of the nearest `clipGroup3d` component at the node or above it, in the render world of its tree, or no valid group.
    [[nodiscard]] ClipGroup3D findClipGroup(const nodes3d::Node3D& node) const;

    // Places the instances and the clip groups of every tree, which the 3D graphics plugin runs before each frame draws.
    void sync();

    // Notes the node whose component shows a part, such as a sprite, and forgets it as the component lets go of the part.
    void keepPart(const RenderWorld3D::Part& part, const nodes3d::Node3D& node) const;
    void forgetPart(const RenderWorld3D::Part& part) const noexcept;

    // The node whose mesh, sprite, text or panel shows as the instance of the world, or nothing when no node holds it.
    [[nodiscard]] std::optional<nodes3d::Node3D> findNode(const RenderWorld3D& world, MeshInstance3D instance) const;

    // Places an instance of a node at the transform of the node in the space that its parent and what it inherits make, and moves the node of an instance.
    bool place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const override;
    void move(RenderWorld3D& world, MeshInstance3D instance, const math::Mat4& transform) const override;

    // What a component of this type holds, until a component of its pool goes. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static const Entry& getEntry(const nodes::Component& component);

    // The box in the world that holds the meshes and the clouds of splats at a node and below it, or nothing without one. A skinned or morphed mesh, a cloud and a batch of copies count with the sphere of their instance as of the last `sync`.
    [[nodiscard]] std::optional<math::Box3D> measure(const nodes3d::Node3D& root) const;

    // Draws the outline around every mesh at a node and below it, as `Pool::setOutline` does, and reads the one of the mesh nearest to the node that draws one.
    void setOutline(const nodes3d::Node3D& root, const std::optional<RenderWorld3D::Outline>& outline) const;
    [[nodiscard]] std::optional<RenderWorld3D::Outline> getOutline(const nodes3d::Node3D& root) const;

    // Draws the skeleton of each animator whose pose bends a mesh of the world that the view shows, where that mesh stands.
    void drawSkeletons(DebugDraw3D& draw, math::Color color) const;

    // Gives a component of this type its mesh and materials, as `Pool::setMesh` does. Throws as `nodes::ComponentStore::locate` does.
    static void setMesh(const nodes::Component& component, Mesh3D mesh, std::vector<Material3D> materials);

    // Gives a component of this type a cloud of gaussian splats, as `Pool::setSplats` does, and reads the cloud it draws, if any.
    static void setSplats(const nodes::Component& component, Splats3D splats);
    [[nodiscard]] static const std::optional<Splats3D>& getSplats(const nodes::Component& component);

    // Gives a component of this type its skin and its morph weights, as `Pool::setSkin` and `Pool::setMorphWeights` do.
    static void setSkin(const nodes::Component& component, std::shared_ptr<const animation3d::Skin3D> skin);
    static void setMorphWeights(const nodes::Component& component, std::span<const float> weights);

    // Gives a component of this type the attributes of its instance, as `Pool::setAttributes` does, and reads them.
    static void setAttributes(const nodes::Component& component, std::vector<math::Vec4> attributes);
    [[nodiscard]] static std::span<const math::Vec4> getAttributes(const nodes::Component& component);

    // Gives a component of this type its copies, as `Pool::setCopies` does, and reads them.
    static void setCopies(const nodes::Component& component, std::optional<Copies3D> copies);
    [[nodiscard]] static const std::optional<Copies3D>& getCopies(const nodes::Component& component);

    // The morph weights that a component of this type starts from, which the tracks of weights of the animator above it replace while they play.
    [[nodiscard]] static std::span<const float> getMorphWeights(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "mesh3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    // The places of the components of this type at a node and below it, the ones nearest to the node first.
    [[nodiscard]] std::vector<nodes::ComponentStore::Place> collect(const nodes3d::Node3D& root) const;

    std::shared_ptr<const LodGroupComponent3D> lodGroups;
    std::shared_ptr<const ClipGroupComponent3D> clipGroups;
    std::shared_ptr<const nodes::ComponentType> animators;
    std::shared_ptr<Attachments> attachments;
};

} // namespace haylen::graphics3d
