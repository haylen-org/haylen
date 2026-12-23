#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/LightComponent3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/MeshInspector3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/PropertyInspector.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::graphics3d {

// The root `worlds3d` of the inspector: every world with a tree of 3D by its number, with the time of its render world, its tree of nodes with their properties and components, and the instances and lights of its render world, those of nodes and those that the app added itself, each instance with its mesh and its materials. It edits what the app may set through the setters that the app uses, and marks the selected node, instance or light in every view of its world.
class WorldInspector3D final : public debug::Inspector::Root {
  public:
    static constexpr std::string_view kName = "worlds3d";

    // The plugin of the nodes must outlive the root.
    WorldInspector3D(nodes::NodesPlugin& nodesPlugin, const core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<const LightComponent3D> lightType);

    void summarize(std::string& value) override;
    void list(std::span<const std::string> path, debug::Inspector::Listing& listing) override;
    void set(std::span<const std::string> path, std::string_view text) override;
    void highlight(std::span<const std::string> path) override;

    // Marks what the last highlight selected in the drawing of a view of its world: the axes of a node, the box of a mesh and the shape of a light, through every surface.
    void mark(DebugDraw3D& draw) const;

  private:
    static constexpr std::string_view kNodes = "nodes";
    static constexpr std::string_view kInstances = "instances";
    static constexpr std::string_view kLights = "lights";
    static constexpr std::string_view kTime = "time";
    static constexpr std::string_view kTimeScale = "timeScale";
    static constexpr std::string_view kPosition = "position";
    static constexpr std::string_view kDirection = "direction";
    static constexpr std::string_view kProfile = "profile";

    // The accent of the selection of the debug tools, the colors of the three axes, how thick the lines of a mark are in points and how long the axes of a node are in meters.
    static constexpr math::Color kAccent{0.48F, 0.74F, 1.0F, 1.0F};
    static constexpr math::Color kAxisX{0.93F, 0.27F, 0.27F, 1.0F};
    static constexpr math::Color kAxisY{0.35F, 0.80F, 0.35F, 1.0F};
    static constexpr math::Color kAxisZ{0.30F, 0.50F, 1.0F, 1.0F};
    static constexpr DebugDraw3D::Style kMarkStyle{.thickness = 2.0F, .depthTest = false};
    static constexpr float kAxis = 0.5F;

    // A world while the inspector reads it: its tree and its render world, which is null until something of the world draws.
    struct Place {
        std::shared_ptr<nodes3d::NodeTree3D> tree{};
        std::shared_ptr<RenderWorld3D> render{};
    };

    // The node that the start of a path under `nodes` leads to, invalid for the roots of the tree, and the keys after it.
    struct Reached {
        nodes3d::Node3D node{};
        std::span<const std::string> rest{};
    };

    // What the inspector selected: a node, an instance or a light of a render world, of which only one holds.
    struct Selection {
        std::weak_ptr<nodes3d::NodeTree3D> tree{};
        std::weak_ptr<const RenderWorld3D> render{};
        nodes3d::Node3D node{};
        MeshInstance3D instance{};
        LightInstance3D light{};
    };

    [[nodiscard]] Place find(std::string_view number) const;
    [[noreturn]] static void refuse(std::span<const std::string> path);

    void listWorlds(debug::Inspector::Writer& entries) const;
    static void listWorld(const Place& place, debug::Inspector::Writer& entries);
    static void listInstances(const RenderWorld3D& world, debug::Inspector::Writer& entries);
    static void listLights(const RenderWorld3D& world, debug::Inspector::Writer& entries);
    static void listChildren(const std::vector<nodes3d::Node3D>& children, debug::Inspector::Writer& entries);
    void listNode(const nodes3d::Node3D& node, debug::Inspector::Writer& entries);
    void listComponent(const nodes::Component& component, debug::Inspector::Writer& entries);
    void listInstance(const Place& place, MeshInstance3D instance, debug::Inspector::Writer& entries);
    void listLight(const Place& place, LightInstance3D light, debug::Inspector::Listing& listing);

    // Lists and sets the values under the keys of a path after `nodes`, `instances` and `lights`, and returns `false` for keys that lead nowhere.
    [[nodiscard]] bool listNodes(const Place& place, std::span<const std::string> keys, debug::Inspector::Listing& listing);
    [[nodiscard]] bool listInstancesAt(const Place& place, std::span<const std::string> keys, debug::Inspector::Listing& listing);
    [[nodiscard]] bool listLightsAt(const Place& place, std::span<const std::string> keys, debug::Inspector::Listing& listing);
    [[nodiscard]] bool setNode(const Place& place, std::span<const std::string> keys, std::string_view text);
    [[nodiscard]] bool setInstance(const Place& place, std::span<const std::string> keys, std::string_view text);
    [[nodiscard]] bool setLight(const Place& place, std::span<const std::string> keys, std::string_view text);

    // The key of a node, its name and its index in the tree, and of a component, the name of its type, without the dots that part the keys of a path.
    [[nodiscard]] static std::string makeKey(const nodes::Node& node);
    [[nodiscard]] static std::string makeKey(std::string_view name);
    [[nodiscard]] static Reached reach(const nodes3d::NodeTree3D& tree, std::span<const std::string> keys);
    [[nodiscard]] static std::optional<nodes::Component> findComponent(const nodes3d::Node3D& node, std::string_view key);
    [[nodiscard]] static std::optional<MeshInstance3D> findInstance(const RenderWorld3D& world, std::string_view slot);
    [[nodiscard]] static std::optional<LightInstance3D> findLight(const RenderWorld3D& world, std::string_view slot);

    // The settings of an instance that no node holds, in the values of the component of meshes, and the instance that takes them.
    [[nodiscard]] static MeshComponent3D::Settings readSettings(const RenderWorld3D& world, MeshInstance3D instance);
    static void applySettings(RenderWorld3D& world, MeshInstance3D instance, const MeshComponent3D::Settings& settings);

    static void addVector(debug::Inspector::Writer& entries, std::string_view key, math::Vec3 value, std::string_view unit);
    [[nodiscard]] static math::Vec3 readVector(std::string_view key, std::string_view text);

    void markNode(DebugDraw3D& draw, const nodes3d::Node3D& node) const;
    static void markInstance(DebugDraw3D& draw, const RenderWorld3D& world, MeshInstance3D instance);

    nodes::NodesPlugin& plugin;
    std::shared_ptr<const MeshComponent3D> meshes;
    std::shared_ptr<const LightComponent3D> lights;
    const core::TypeDescriptor& nodeType;
    MeshInspector3D meshInspector;
    debug::PropertyInspector properties;
    Selection selection;
};

} // namespace haylen::graphics3d
