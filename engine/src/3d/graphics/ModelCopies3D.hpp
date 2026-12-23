#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "3d/graphics/ModelInstancer3D.hpp"
#include "3d/graphics/ModelNodes3D.hpp"
#include "3d/graphics/ModelRoot3D.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::graphics3d {

struct ModelMedia3D;

// The copies of models that the app placed in trees, and the clones of their roots that their trees made, each a copy of its own, which a file that hot reload reads again changes in place. Every handle of the model shows the new file. In each copy, the nodes of the file match the nodes of the new file by their paths of names: a node that stays keeps its transform and the components and children that the app gave it and takes the mesh, the materials, the skin and the morph weights of the new file, while a material that the app gave its mesh stays, a node that the file lost goes with its subtree, and a node that the file gained is placed where the file puts it. Every `animator3d` component that holds the skeleton or the clips of the model takes the new skeleton and the clips of the same names, and every other `mesh3d`, `lines3d` and `points3d` component that shows a mesh, lines or points of the model takes those of the same place in the new file.
class ModelCopies3D final {
  public:
    // The videos and the sounds of the models play for the copies, and must outlive them.
    ModelCopies3D(ModelInstancer3D::Types kinds, ModelMedia3D& playing) noexcept : types(std::move(kinds)), media(playing) {}

    // The component types that the copies are made of.
    [[nodiscard]] const ModelInstancer3D::Types& getTypes() const noexcept {
        return types;
    }

    // Returns the place of the scene of a model by its name. Throws `std::invalid_argument` for a name that no scene of the model has.
    [[nodiscard]] static std::size_t requireScene(const Model3D& model, std::string_view name);

    // Places a copy of the scene at a place among those of the model, or of the scene that its file shows, as `ModelInstancer3D::instantiate` does, and keeps it with the node of the tree of each node of the file while its root lives, which keeps the model too.
    [[nodiscard]] nodes3d::Node3D instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::optional<std::size_t> scene);

    // Puts the content of `fresh` into `model`, into its copies and into the components of every tree of `nodes`, or of no tree when the app leaves out the nodes. A copy keeps the variant of the materials that it shows while the new file has it.
    void reload(Model3D& model, const Model3D& fresh, nodes::NodesPlugin* nodes);

    // Shows a copy with the materials of a variant of the materials of its file, or with those of the file for an empty name, while a material that the app gave a mesh of the copy stays. Throws `std::invalid_argument` for a node that is no root of a copy of a model that lives and for a variant that the file lacks.
    void setVariant(const nodes3d::Node3D& root, std::string_view variant);

    // The variant of the materials that a copy shows, empty for the materials of the file. Throws as `setVariant` does.
    [[nodiscard]] const std::string& getVariant(const nodes3d::Node3D& root) const;

    // The material of the copy of a root that takes the place of a material of its file, which a clip or a behavior graph of the file animates in that copy alone: the first call makes it from the material of the file and puts it in every slot of the meshes of the copy that shows that material, in every variant, and it keeps the last values it took until hot reload reads the file again. Throws `std::invalid_argument` for a root of no copy of a model that lives and for a material that the file lacks.
    [[nodiscard]] Material3D getAnimatedMaterial(const ModelRoot3D& root, std::size_t material);

    // The material of the file that a material of `getAnimatedMaterial` takes the place of in a copy, whose values are the rest of what clips animate, and which this call never makes. Throws as `getAnimatedMaterial` does.
    [[nodiscard]] Material3D getFileMaterial(const ModelRoot3D& root, std::size_t material);

    // The material that a copy shows in place of a material of its file: the one of `getAnimatedMaterial` once something animates it, and the material of the file before. Throws as `getAnimatedMaterial` does.
    [[nodiscard]] Material3D getShownMaterial(const ModelRoot3D& root, std::size_t material);

    // The model of the copy whose root is the node and the node of the tree of each node of its file, or none for a node that is no root of a copy of a model that lives.
    struct Placed {
        Model3D model{};
        std::vector<nodes3d::Node3D> nodes{};
    };
    [[nodiscard]] std::optional<Placed> findPlaced(const nodes3d::Node3D& root);

    // Whether the file of the copy that placed the node lets a person select or hover it, by the marks of `KHR_node_selectability` and `KHR_node_hoverability` on it and on the nodes that hold it, and true for a node of no copy.
    [[nodiscard]] bool allows(const nodes3d::Node3D& node, ModelNodes3D::Action action);

  private:
    struct Copy {
        const void* state = nullptr;
        std::weak_ptr<Model3D::State> alive;
        nodes3d::Node3D root;
        std::vector<nodes3d::Node3D> nodes;

        // The keys of the root, which `add` reads while the tree lives.
        ModelRoot3D keys{};
        std::string variant{};

        // The name of the scene that the copy shows, or none for the scene that the file shows.
        std::optional<std::string> scene;

        // The materials of the file that clips animate in this copy, by their place in the file, with the material of the copy that takes the place of each.
        std::vector<std::pair<std::size_t, Material3D>> animated{};
    };

    // One reload: the content that the model had, the content it takes and the component types of the copies.
    class Change final {
      public:
        Change(const Model3D& previous, const Model3D& current, const ModelInstancer3D::Types& kinds);

        // Brings a copy to the new file and adds the nodes that the file lost to `lost`, which the caller destroys once every copy stands.
        void refreshCopy(Copy& copy, std::vector<nodes3d::Node3D>& lost) const;
        void refreshTree(nodes::NodeTree& tree) const;

      private:
        void refreshNodes(const Copy& copy, std::vector<nodes3d::Node3D>& placed, std::vector<nodes3d::Node3D>& lost) const;
        void placeNodes(const Copy& copy, std::vector<nodes3d::Node3D>& placed) const;
        void refreshNode(std::size_t from, std::size_t to, const nodes3d::Node3D& node) const;

        // Gives a node the probes of the new file in place of those of the file before.
        template <typename Type, typename Value> static void refreshBox(const nodes3d::Node3D& node, const std::shared_ptr<const nodes::ComponentType>& type, const std::optional<Value>& was, const std::optional<Value>& is);
        void refreshMesh(std::size_t from, std::size_t to, const nodes3d::Node3D& node) const;
        void refreshMeshes(nodes::ComponentPool& pool) const;

        // Gives the lines and the points of a node the data of the new file, while those that the app gave the node stay.
        void refreshStrokes(std::size_t from, std::size_t to, const nodes3d::Node3D& node) const;
        void refreshLines(nodes::ComponentPool& pool) const;
        void refreshPoints(nodes::ComponentPool& pool) const;
        void refreshPointClouds(nodes::ComponentPool& pool) const;
        void refreshAnimator(animation3d::Animator3D animator) const;
        void addAnimator(const nodes3d::Node3D& root) const;
        void refreshBehavior(const nodes3d::Node3D& root) const;
        [[nodiscard]] std::vector<Material3D> getMaterials(std::size_t mesh, const std::vector<Material3D>& held) const;
        [[nodiscard]] std::vector<float> getStartWeights(const Model3D& model, std::size_t node) const;
        [[nodiscard]] std::shared_ptr<const animation3d::Skin3D> getSkin(const std::shared_ptr<const animation3d::Skin3D>& held) const;
        [[nodiscard]] std::shared_ptr<const animation3d::Clip3D> findClip(const std::string& name) const;

        // The key of each node of a model: its path of names from the root of the file, with the count of the nodes before it of the same path, so two siblings of one name each keep their own.
        [[nodiscard]] static std::vector<std::string> getKeys(const Model3D& model);
        [[nodiscard]] static std::string getPath(const Model3D& model, std::size_t node);

        const Model3D& before;
        const Model3D& after;
        const ModelInstancer3D::Types& types;
        std::vector<std::string> previousKeys;
        std::vector<std::string> currentKeys;
        std::unordered_map<std::string, std::size_t> previousNodes;
        std::unordered_map<std::string, std::size_t> currentNodes;
    };

    // Adds a copy to the list, whose tree the copies then follow for the clones of the root.
    void add(Copy copy);

    // Places the emitters of the model of a copy with its nodes, in the scene that the copy shows, or that the file shows once it lost that one.
    void placeSounds(const Model3D& model, const Copy& copy) const;
    void follow(nodes3d::NodeTree3D& tree);

    // Keeps the clone of the root of a copy as a copy of its own, whose nodes stand at the same places under the clone, with materials of its own for those that something animates.
    void addClone(const nodes::Node& from, const nodes::Node& clone);

    // The copy of a root, or null for one that is no root of a copy of a model that lives.
    [[nodiscard]] Copy* find(const ModelRoot3D& root);

    // The copy of a root, for what animates its materials. Throws as `getAnimatedMaterial` does.
    [[nodiscard]] Copy& findAnimatedCopy(const ModelRoot3D& root);
    [[nodiscard]] static Material3D getFileMaterial(const Copy& copy, std::size_t material);

    // The place of the copy of a root among the copies. Throws as `setVariant` does.
    [[nodiscard]] std::size_t findCopy(const nodes3d::Node3D& root) const;
    void showVariant(const Copy& copy, const Model3D& model, std::optional<std::size_t> variant) const;

    // Puts back the materials of the file in the place of the materials that clips animate in a copy.
    void restoreMaterials(Copy& copy) const;
    void replaceMaterial(const Copy& copy, const Material3D& from, const Material3D& to) const;

    // The materials of a model are those of its file and the default material of glTF that its slots without a material share.
    [[nodiscard]] static bool ownsMaterial(const Model3D& model, const Material3D& material);

    ModelInstancer3D::Types types;
    ModelMedia3D& media;
    std::vector<Copy> copies;

    // The place of each copy by its root, which the copies that leave the list make again.
    std::unordered_map<ModelRoot3D, std::size_t, ModelRoot3D::Hash> roots;
    bool rootsCurrent = true;

    // The trees that hold copies, with what hears the clones of each one while it lives.
    std::unordered_map<const nodes::NodeTree*, core::Connection> trees;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
