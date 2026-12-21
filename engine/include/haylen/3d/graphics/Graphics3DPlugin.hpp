#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::graphics3d {
class MeshComponent3D;
}

namespace haylen::nodes {
class Component;
class ComponentType;
} // namespace haylen::nodes

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::graphics3d {

// Owns the 3D renderer of the engine and the shader packages of 3D that the app declares the features of in the `graphics3d` section of `haylen.json`, which it reads before any Lua runs with the camera that the cameras of the app start from, and adds the renderer to the frame composer as a source of the frame, so the views of 3D take their places among the canvases of 2D, and offers the scene transitions of 3D to the scene manager by their names. A plugin draws in 3D through `getRenderer`. It registers the `mesh3d` component type of 3D nodes, whose instances show in the render world that their tree is attached to with `attachTree`.
class Graphics3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.graphics3d.Graphics3D";
    static constexpr std::string_view kSection = "graphics3d";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // The captures of the renderer draw their next frame once the app drew, over everything else of the frame, and a frame whose views or captures waited for the shader packages of 3D is incomplete.
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Throws `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] Renderer3D& getRenderer() const;
    [[nodiscard]] const Shaders3D& getShaders() const;

    // The settings of the `graphics3d` section of `haylen.json`, whose camera every camera that `graphics3d.newCamera` makes starts from.
    [[nodiscard]] const RenderSettings3D& getSettings() const noexcept {
        return settings;
    }

    // The most lights that one view takes, from the key `lights` of the `graphics3d` section of `haylen.json`.
    [[nodiscard]] std::uint32_t getLightBudget() const noexcept {
        return settings.lights;
    }

    // Places the instances of the `mesh3d` components of every tree before the frame draws, which costs as much as the nodes that moved.
    void syncMeshes(core::Engine& engine, const core::Plugin::StageContext& context);

    // Attaches a tree of 3D nodes to a render world, in place of the world it had, so the meshes of the tree show in that world. The attachment ends with the tree, with the world or with `detachTree`.
    void attachTree(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<RenderWorld3D>& world);
    void detachTree(const nodes3d::NodeTree3D& tree);

    // The render world that the tree is attached to while both live, or null.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> findTreeWorld(const nodes3d::NodeTree3D& tree) const;

    // The `mesh3d` component type, and the mesh and materials that a component of it shows from the next frame. Throws `std::invalid_argument` for a component of another type, an invalid mesh, no material or an invalid material, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getMeshType() const noexcept;
    void setMesh(const nodes::Component& component, Mesh3D mesh, std::vector<Material3D> materials) const;

    // The node of 3D whose `mesh3d` component shows as the instance of the world, or nothing when no node holds it, such as for the inspector of the debug tools, which edits a node that a pick of its instance selects.
    [[nodiscard]] std::optional<nodes3d::Node3D> findNode(const RenderWorld3D& world, MeshInstance3D instance) const;

  private:
    // A view that adapts its exposure keeps moving it, a capture draws over several frames and a view waits for the shader packages of 3D to read, so an app that redraws on change keeps drawing while one does.
    [[nodiscard]] bool isMoving() const;

    RenderSettings3D settings;
    std::unique_ptr<Shaders3D> shaders;
    std::unique_ptr<Renderer3D> renderer;
    std::vector<core::Connection> transitions;
    std::shared_ptr<MeshComponent3D> mesh;
    core::Connection meshPicks;
    HaylenObject nodesObject{};
    HaylenObject drawingsObject{};
    // Whether the swapchains of the GPU device hold extended range, which the device settles when it is made.
    bool extendedRange = false;
};

} // namespace haylen::graphics3d
