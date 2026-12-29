#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/AssetIds.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/NamedEntries.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabKinds.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::nodes3d {
class FollowComponent3D;
class Origins3DService;
} // namespace haylen::nodes3d

namespace haylen::nodes {

class ComponentTypesService;
class NodeObjects;
class Prefab;
class PrefabBuild;
class PrefabKindsService;
class PrefabsService;
class TreesService;
class WorldsService;

// Holds the registry of the component types of the nodes of both dimensions, where built-in types and the types of plugins register, registers the `prefab` asset type for `.prefab` files, which are checked on a worker thread and load the prefabs that they name first, the `listener2d` and `listener3d` component types, which place the listener of the mixer while one runs, the `sound3d` component type, which plays a sound at a 3D node, and the `path3d`, `pathFollower3d`, `follow3d` and `marker3d` component types, which move 3D nodes along paths and after other nodes and mark places, and runs the trees of the worlds that it makes: their components in the fixed steps, before the scenes update and after them, by the process mode of each tree while their world is not paused, and then the update of each tree on the job system, so the world state of every node is current before anything draws. Plugins of every language add component types through `haylen.nodes.ComponentTypes`, whose components receive their nodes as objects of the registered types `Node2D` and `Node3D`, reach the trees and their nodes by their keys through `haylen.nodes.Trees`, make worlds through `haylen.nodes.Worlds`, build prefabs through `haylen.nodes.Prefabs` and add kinds of prefabs through `haylen.nodes.PrefabKinds`. The origins of the 3D trees that follow a node move at the start of every fixed step, and `haylen.nodes.Origins3D` publishes every move.
class NodesPlugin final : public core::Plugin, private core::NamedEntries<ComponentType>::Holder {
  public:
    static constexpr std::string_view kService = "haylen.nodes.Nodes";

    NodesPlugin();
    ~NodesPlugin() override;

    NodesPlugin(const NodesPlugin&) = delete;
    NodesPlugin& operator=(const NodesPlugin&) = delete;
    NodesPlugin(NodesPlugin&&) = delete;
    NodesPlugin& operator=(NodesPlugin&&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void buildPrefabs(core::Engine& engine, const core::Plugin::StageContext& context);
    void beginStep(core::Engine& engine, const core::Plugin::StageContext& context);
    void fixedUpdate(core::Engine& engine, const core::Plugin::StageContext& context);
    void blendSteps(core::Engine& engine, const core::Plugin::StageContext& context);
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    void moveNodes(core::Engine& engine, const core::Plugin::StageContext& context);
    void placeFollowers(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] ComponentTypes& getComponentTypes() noexcept {
        return types;
    }

    // The kinds of assets that the key `prefab` of a description names, where a plugin adds the kind of an asset type that it builds nodes from.
    [[nodiscard]] PrefabKinds& getPrefabKinds() noexcept {
        return prefabKinds;
    }

    // Makes the content of an asset that builds its own nodes, such as a model, for its kind of prefab: the build runs once in a world of its own, and what its nodes save is what the instances change and compare with. The build makes the same nodes in the same order every time. Throws as the build does, and `std::invalid_argument` for nodes that nest deeper than `NodeSerializer::kMaxDepth` levels.
    [[nodiscard]] std::shared_ptr<const PrefabContent> createContent(std::string path, core::Json options, Dimension dimension, PrefabContent::Build build);

    // How a prefab builds over frames: under a parent, or at the root of the tree for an invalid one, with overrides and a listener as `Prefab::instantiate` takes them, for an owner whose end gives the build up.
    struct InstanceOptions {
        Node parent{};
        core::Json overrides = core::Json::object();
        core::Lifetime owner{};
        MissingNode::Listener onMissing{};
    };

    // Receives the root of a prefab that stands whole, or why its build failed, with the code `core::Failure::kCancelled` for a build whose world, parent or root went before it ended.
    using InstanceCallback = std::function<void(core::Result<Node> root)>;

    // Builds a prefab in a tree of a world over frames, so a large one never holds up a frame: what it names and the assets of its components load in the background, and its nodes join the tree within the build budget of each frame, under a root that stays off until the last of them stands. The build calls back on the frame thread, never once the owner ended, and one that ends early takes its nodes away in the next frame. Throws `std::invalid_argument` for a prefab of another dimension than the tree, for a parent of another tree and for overrides of another shape.
    void instantiateAsync(std::shared_ptr<const Prefab> prefab, const std::shared_ptr<NodeTree>& tree, InstanceOptions options, InstanceCallback done);

    // The time in seconds that the builds of prefabs take from each frame, where at least one step runs, such as a node or a whole model. Throws `std::invalid_argument` for a negative time.
    void setBuildBudget(double seconds);
    [[nodiscard]] double getBuildBudget() const noexcept {
        return buildBudget;
    }

    static constexpr double kDefaultBuildBudget = 0.004;

    // Whether a world that lives holds the tree.
    [[nodiscard]] bool holdsTree(const NodeTree& tree) const;

    // Returns the tree with the key, as `NodeTree::getKey` tells it, or null when no world that lives holds it.
    [[nodiscard]] std::shared_ptr<NodeTree> findTree(std::uint64_t key) const;

    // Registers a type that leaves when its connection disconnects or its owner ends, which takes its components out of every tree. A type of the name of one whose owner retires, as `core::Lifetime::isRetiring` tells while a hot reload runs, waits for that one to leave and takes its place, with its components when `ComponentType::takeOver` keeps them. Throws as `ComponentTypes::add` does.
    core::Connection addComponentType(std::shared_ptr<ComponentType> type, core::Lifetime owner = {});

    // Tells the listeners of a component, which `Component::on` added, an event that its type names, with the value of the event. The code of the type alone tells its events, and a type of the engine tells them itself. An event that a component tells while the components of a phase run reaches the listeners once those of its type ran in every tree, since a listener may change the trees, and any other reaches them at once. Throws `std::invalid_argument` for a component that is gone and for an event that the type does not name.
    void emit(const Component& component, std::string_view event, core::Variant value = {});

    // Makes a world, whose trees the plugin runs while something else holds the world, such as the scene that owns it.
    [[nodiscard]] std::shared_ptr<World> createWorld();

    // Visits every world that lives in the order they were made, such as a tool that lists them.
    template <typename Visit> void forEachWorld(Visit visit) {
        worlds.forEach(visit);
    }

    // Visits every tree of the worlds that live, and only those of the worlds that are not paused when `running` asks for it, such as a plugin that carries a changed asset into the components of every tree. The visit holds the tree, so a component that destroys its world finishes its run.
    template <typename Visit> void forEachTree(bool running, Visit visit) {
        // clang-format off
        worlds.forEach([running, &visit](World& world) {
            if (running && world.isPaused()) {
                return;
            }

            for (const Dimension dimension : World::kDimensions) {
                if (const std::shared_ptr<NodeTree> tree = world.findTree(dimension)) {
                    visit(*tree);
                }
            }
        });
        // clang-format on
    }

  private:
    friend class World;

    // The component types that `addComponentType` registered join and leave the registry and the trees through these.
    void addEntry(const std::shared_ptr<ComponentType>& type) override;
    void removeEntry(const ComponentType& type) override;
    bool takeOver(ComponentType& held, ComponentType& added) override;

    // Adds the asset type of the `.prefab` files and the kind of prefab that they are.
    void addPrefabs(assets::Manager& manager);

    // Whether a component of a tree that runs moves by itself, so an app that redraws on change draws while an animator plays.
    [[nodiscard]] bool isMoving() const;

    // An event that a component told while the components of a phase ran.
    struct ToldEvent {
        Component component;
        HaylenName name = 0;
        core::Variant value;
    };

    void run(core::Engine& engine, Phase phase, float seconds);
    void run(const ComponentType& type, Phase phase, float seconds);
    void deliverEvents();

    // Lets the pools of the type gather what their components ask before any tree runs the phase.
    void gatherQuestions(const ComponentType& type, Phase phase, float seconds);
    void updateTrees(core::Engine& engine);

    // Makes an empty tree of the dimension for the world with the number.
    [[nodiscard]] std::shared_ptr<NodeTree> createTree(Dimension dimension, std::uint32_t world) const;

    // Runs the components of the type in the tree, whose origin stays where it is meanwhile.
    static void runType(NodeTree& tree, const ComponentType& type, Phase phase, float seconds);

    // Whether a component of a tree of the world that runs moves by itself.
    [[nodiscard]] bool isAnimating(const World& world) const;

    // The clock of the engine, whose pause decides which trees run.
    const core::FrameClock* clock = nullptr;
    const assets::AssetIds* assetIds = nullptr;
    ComponentTypes types;
    PrefabKinds prefabKinds;

    // The prefabs that build over frames, in the order they were asked for.
    std::vector<std::shared_ptr<PrefabBuild>> builds;
    double buildBudget = kDefaultBuildBudget;
    assets::Manager* assets = nullptr;

    // The types that `addComponentType` registered, which hot reload hands over.
    core::NamedEntries<ComponentType> addedTypes{*this};

    // The nodes that follow others, which run once every other type moved its nodes.
    std::shared_ptr<nodes3d::FollowComponent3D> follows;

    // The types that run a phase, taken before any of them finishes it, so a type that a script adds or removes then changes nothing of the phase.
    std::vector<std::shared_ptr<const ComponentType>> phaseTypes;

    // Whether the components of a phase run, the events that they told meanwhile and those that reach their listeners now, whose lists keep their storage between frames.
    bool runningPhase = false;
    std::vector<ToldEvent> toldEvents;
    std::vector<ToldEvent> deliveredEvents;
    HaylenObject mixerObject{};
    core::LiveObjects<World> worlds;
    std::uint32_t worldCount = 0;

    // The objects that lend the nodes of each dimension to the component types of plugins, which register the types of the nodes as the plugin starts.
    std::unique_ptr<NodeObjects> objects2D;
    std::unique_ptr<NodeObjects> objects3D;
    std::unique_ptr<ComponentTypesService> componentTypesService;
    std::unique_ptr<TreesService> treesService;
    std::unique_ptr<WorldsService> worldsService;
    std::unique_ptr<PrefabsService> prefabsService;
    std::unique_ptr<PrefabKindsService> prefabKindsService;
    std::unique_ptr<nodes3d::Origins3DService> originsService;
    HaylenObject typesObject{};
    HaylenObject eventsObject{};
};

} // namespace haylen::nodes
