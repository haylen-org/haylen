#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ModelInstancer3D.hpp"
#include "3d/graphics/ModelMaterials3D.hpp"
#include "3d/graphics/ModelPlan3D.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

// Makes the nodes of the document of an export with what they hold: their meshes with skins, copies and levels of detail, their cameras, their lights and their baked probes. The bones of an animator, which live in it, become nodes of their own, as glTF has them.
class ModelScene3D final {
  public:
    // A node of the tree, whose place in the list is its place among the nodes of the document.
    struct Placed {
        nodes3d::Node3D node{};

        // Whether something else than the transform of the node places it, a bone or the parts of its parent that it does not inherit, so the keys of its position and rotation mean nothing in the file.
        bool follows = false;

        // What the linear color of the light of the node was divided by to fit the colors of glTF, which its intensity takes.
        float brightness = 1.0F;

        // Whether the camera of the node keeps its width while the aspect changes, so its angle is not the vertical one of glTF.
        bool keepsWidth = false;
    };

    // The bones of the skeleton of an animator under a node of the document. A skinned mesh that stands elsewhere than its animator holds bones of its own.
    struct Rig {
        std::size_t holder = 0;
        std::vector<std::size_t> bones{};
    };

    // An animator among the nodes, by the place of its node, with its rigs.
    struct Animated {
        std::size_t place = 0;
        animation3d::Animator3D animator;
        std::vector<Rig> rigs{};
    };

    // The aspect is the width of the view over its height, which the cameras that keep their width take.
    ModelScene3D(ModelPlan3D& target, ModelMaterials3D& surfaces, const ModelInstancer3D::Types& kinds, float viewAspect) noexcept : plan(target), materials(surfaces), types(kinds), aspect(viewAspect) {}

    // Adds the nodes with everything under them as the roots of the scene, each once, so a node under another one of the list stays under it. Throws `std::invalid_argument` for no nodes, for a node that is gone and for a mesh that keeps no triangles in memory, with a sentence that names its node.
    void add(std::span<const nodes3d::Node3D> nodes);

    [[nodiscard]] std::span<const Placed> getPlaced() const noexcept {
        return placed;
    }
    [[nodiscard]] std::span<const Animated> getAnimated() const noexcept {
        return animated;
    }

    // The place of a node of the tree, or none for a node outside the export.
    [[nodiscard]] std::optional<std::size_t> find(const nodes3d::Node3D& node) const;

    // The parts of a matrix without shear as glTF takes them, also of one that squashes its space flat, whose scale is 0 along each axis that it squashes.
    [[nodiscard]] static math::Transform3D split(const math::Mat4& matrix);

  private:
    using NodeKey = std::pair<const nodes::NodeTree*, std::uint64_t>;
    using MeshKey = std::tuple<std::uint32_t, std::size_t, bool, std::uint32_t, std::uint32_t, std::vector<std::size_t>>;

    [[nodiscard]] static NodeKey getKey(const nodes3d::Node3D& node);
    void addNode(const nodes3d::Node3D& node, std::optional<std::size_t> parent);
    [[nodiscard]] math::Transform3D getTransform(const nodes3d::Node3D& node, std::optional<std::size_t> parent) const;
    void addParts(std::size_t place);
    void addMesh(std::size_t place, const MeshComponent3D::Entry& entry);
    void addLevels(std::size_t place, const MeshComponent3D::Entry& entry, bool skinned);

    // Gives the levels of detail of a node the transform of the node, whose place they take.
    void placeLevels(std::size_t place);
    void addCamera(std::size_t place, const nodes::Component& component);
    void addLight(std::size_t place, const nodes::Component& component);
    void addLightProbes(std::size_t place, const nodes::Component& component);
    void addReflectionProbe(std::size_t place, const nodes::Component& component);

    // Whether a probe shows what a file holds: the faces of a cube that turn with the box and that the walls of the box place.
    [[nodiscard]] static bool isBaked(const lighting3d::ReflectionProbe3D& probe);

    // The mesh of the document that shows a level of detail of the mesh of a component, or none for a level without triangles.
    [[nodiscard]] std::optional<std::size_t> makeMesh(const MeshComponent3D::Entry& entry, std::size_t level, bool skinned);

    // The skin of the document that bends the mesh of a node, or none where no animator poses it.
    [[nodiscard]] std::optional<std::size_t> makeSkin(std::size_t place, const std::shared_ptr<const animation3d::Skin3D>& skin);

    // The rig of an animator under a node of the document, which the first call makes with the pose that the animator shows.
    [[nodiscard]] const Rig& makeRig(const animation3d::Animator3D& animator, std::size_t holder);

    // Puts a node that follows a bone under that bone.
    void attach(std::size_t place, const nodes::Component& component);

    // The nearest node at or above the node that holds an animator, or an invalid node.
    [[nodiscard]] nodes3d::Node3D findAnimator(nodes3d::Node3D node) const;
    void linkChildren();

    ModelPlan3D& plan;
    ModelMaterials3D& materials;
    const ModelInstancer3D::Types& types;
    float aspect = 1.0F;
    std::vector<Placed> placed;
    std::vector<Animated> animated;
    std::map<NodeKey, std::size_t> places;

    // The parent of each node of the document.
    std::vector<std::optional<std::size_t>> parents;
    std::map<MeshKey, std::size_t> meshes;

    // The rigs by the skeleton and the holder, and the skins by the skin and the holder of its rig.
    std::map<std::pair<const animation3d::Skeleton3D*, std::size_t>, Rig> rigs;
    std::map<std::pair<const animation3d::Skin3D*, std::size_t>, std::size_t> skins;
    std::set<std::string> leftOut;
};

} // namespace haylen::graphics3d
