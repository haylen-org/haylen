#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// Places a model in a tree of 3D nodes under one root node. The nodes of the file become nodes of the tree with their names, transforms and extras, each mesh a `mesh3d` component with its materials and morph weights, its primitives of lines and points a `lines3d` and a `points3d` component of one point of the screen, its large cloud of points a `pointCloud3d` component, each camera a `camera3d` component, each light of `KHR_lights_punctual` a `light3d` component and baked light probes and reflections a `lightProbeGrid3d` and a `reflectionProbe3d` component, a model with a skeleton or clips gets an `animator3d` component on the root that holds them, and a model with behavior graphs a `behavior3d` component there that runs the graph of the file. The bones of the skeleton stay in the animator: a node of the file under a bone follows it through a `boneAttachment3d` component under the root, and a skinned mesh, whose vertices its joints place, sits on a node under the root without a transform of its own, as glTF places it.
class ModelInstancer3D final {
  public:
    // The component types that the nodes of a model take, where the animators and the bone attachments are null when the app leaves out the plugin of 3D animation.
    struct Types {
        std::shared_ptr<const nodes::ComponentType> mesh;
        std::shared_ptr<const nodes::ComponentType> animator;
        std::shared_ptr<const nodes::ComponentType> boneAttachment;
        std::shared_ptr<const nodes::ComponentType> camera;
        std::shared_ptr<const nodes::ComponentType> light;
        std::shared_ptr<const nodes::ComponentType> behavior;
        std::shared_ptr<const nodes::ComponentType> lines;
        std::shared_ptr<const nodes::ComponentType> points;
        std::shared_ptr<const nodes::ComponentType> lightProbeGrid;
        std::shared_ptr<const nodes::ComponentType> reflectionProbe;
        std::shared_ptr<const nodes::ComponentType> pointCloud;
    };

    // Places the scene at a place among those of the model. Throws `std::logic_error` for a model with a skeleton or clips when the types lack the animators, and leaves the tree as it was when anything fails. The node of the tree that each node of the file became goes into `placed` by the index of the node of the file, and stays invalid for a bone without a mesh, a camera or a light, which lives in the animator.
    [[nodiscard]] static nodes3d::Node3D instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::size_t scene, const Types& types, std::vector<nodes3d::Node3D>& placed);

    // Places a node of the file with its descendants in a copy of the model whose root is `root`, under the node of the tree of its parent, as `instantiate` places it, such as a node that a file which hot reload read again gained. Throws as `instantiate` does, and leaves the tree as it was when anything fails.
    static void placeNode(const Model3D& model, std::size_t node, const nodes3d::Node3D& root, const Types& types, std::vector<nodes3d::Node3D>& placed);

    // Gives a node of the tree the part that a node of the file holds, as `instantiate` gives it.
    static void addMesh(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);

    // Gives a node of the tree the lines, the points or the cloud of points of the mesh of a node of the file, where it has them and the node holds no component of them yet, unless the node draws its mesh as copies.
    static void addLines(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);
    static void addPoints(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);
    static void addPointCloud(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);

    // The lines, the points and the cloud that a node of the file draws, or null.
    [[nodiscard]] static std::shared_ptr<const LineData3D> getLines(const Model3D& model, std::size_t node);
    [[nodiscard]] static std::shared_ptr<const PointData3D> getPoints(const Model3D& model, std::size_t node);
    [[nodiscard]] static std::shared_ptr<const PointCloudData3D> getPointCloud(const Model3D& model, std::size_t node);

    // The copies of `EXT_mesh_gpu_instancing` that draw the mesh of a node of a file, or none.
    [[nodiscard]] static std::optional<Copies3D> getCopies(const ModelData3D::Node& node);

    // The place of the mesh of a node in the light map of its materials, which its copies share unless each has its own, or the whole map.
    [[nodiscard]] static math::Vec4 getLightMapPlace(const ModelData3D::Node& node) noexcept;
    static void addCamera(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);
    static void addLightProbes(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);
    static void addReflectionProbe(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);
    static void addLight(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types);

  private:
    ModelInstancer3D(const Model3D& source, nodes3d::NodeTree3D& owner, const Types& kinds, std::vector<nodes3d::Node3D>& made) noexcept : model(source), tree(owner), types(kinds), placed(made) {}

    void build(const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::size_t scene);
    void place(std::size_t node, const nodes3d::Node3D& parent, const std::string& bone);
    [[nodiscard]] nodes3d::Node3D addBoneFollower(std::size_t node, const std::string& bone);
    void addParts(std::size_t node, const nodes3d::Node3D& holder);
    [[nodiscard]] nodes3d::NodeProperties3D getProperties(std::size_t node) const;

    const Model3D& model;
    nodes3d::NodeTree3D& tree;
    const Types& types;
    std::vector<nodes3d::Node3D>& placed;
    nodes3d::Node3D root{};
};

} // namespace haylen::graphics3d
