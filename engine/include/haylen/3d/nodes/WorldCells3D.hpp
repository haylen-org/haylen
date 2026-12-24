#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/OriginShift3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::nodes {
class NodesPlugin;
class Prefab;
} // namespace haylen::nodes

namespace haylen::nodes3d {

class NodeTree3D;

// The cells of a world too large to stand at once, such as the districts of a city, each a prefab in its place that loads as a viewer comes near and leaves as every viewer goes away. A cell builds over frames through `NodesPlugin::instantiateAsync`, which first brings content that is not on the device, and shows a light prefab of its own, its far view, until its nodes stand and once they left. The two change places through a component of the type `lodGroup3d`, so they fade into each other and nothing pops in, and an app without that type, such as a dedicated server, streams the nodes alone, without far views. The distances are in meters from a viewer to the bounds of a cell, and all cells lie in the space of one root node, which the app may move and turn but not scale. Without a parent that space is the world, whose places are of 64 bits, so the root stays near the origin of the tree as it moves and the cells take the difference, and a cell a thousand kilometers away stands as exactly as one at zero. The end of the cells emits nothing, so an app that saves what changed in them first updates without a viewer, which tells of every cell that leaves while its nodes still stand. Every call runs on the frame thread, and code of the app runs only once a call finished its own work.
class WorldCells3D final {
  public:
    // A cell in the space of the root. The prefabs are files that `Prefab::of` names or prefabs made in code, and a cell without a far prefab shows nothing until its nodes stand. The bounds are in the space of the cell, around everything that it holds.
    struct Cell {
        std::string name{};
        std::shared_ptr<const nodes::Prefab> prefab{};
        std::shared_ptr<const nodes::Prefab> farPrefab{};
        math::DVec3 position{};
        math::Quat rotation{};
        math::Box3D bounds{};

        // The changes that the next nodes of the cell take, as `Prefab::instantiate` takes them, such as those that the app saved as the cell unloaded.
        core::Json overrides = core::Json::object();

        // An asset group that loads before the nodes and stays while the cell holds them, whose content comes to the device in one request. The group belongs to the cells that name it, and the last of them unloads it, whoever else preloaded it.
        std::string group{};

        // The distance at which the nodes load, instead of the one of the options.
        std::optional<float> loadDistance{};

        // The share of the view below which the far view shows although the nodes stand, or 0 to show the nodes at any distance.
        float farScreenSize = 0.0F;
    };

    struct Options {
        // The nodes of a cell load once a viewer comes this near, and its far view once one comes within the far distance.
        float loadDistance = 256.0F;
        float farDistance = std::numeric_limits<float>::infinity();

        // What loaded leaves once every viewer is this much farther than the distance it loaded at, so a viewer that moves to and fro at the edge does not load a cell each time.
        float unloadMargin = 64.0F;

        // How many prefabs build at once, the nearest ones first.
        std::size_t maxLoads = 2;

        // The seconds after which a cell that failed tries again while a viewer is near.
        float retryDelay = 5.0F;

        // The seconds that the nodes stay once the far view shows again, at least the longest `lodFadeDuration` of the cameras.
        float fadeDuration = 0.25F;

        // The node that holds the cells, whose space then has the precision of its floats, or the root of the tree for an invalid one.
        Node3D parent{};
    };

    // Where a cell is on its way: `Unloading` still holds the nodes while the far view takes their place, and `Failed` waits to try again.
    enum class State : std::uint8_t {
        Unloaded,
        Loading,
        Loaded,
        Unloading,
        Failed,
    };

    // A cell that entered a state, with the reason for one that failed.
    struct Change {
        std::string name{};
        State state = State::Unloaded;
        std::string error{};
    };

    // Receives the reasons of the cells in reach that failed, each with the name of its cell, once the others stand.
    using ReadyCallback = std::function<void(std::vector<std::string> failures)>;

    static constexpr std::size_t kMaxCells = std::size_t{1} << 16U;

    // Makes the root node of the cells in the tree. The plugin and the assets outlive the cells. Throws `std::invalid_argument` for options out of their range and a parent of another tree.
    WorldCells3D(nodes::NodesPlugin& plugin, assets::Manager& manager, NodeTree3D& tree, const Options& value);

    // Ends the builds and leaves the nodes that stand, whose listeners must not run in a destructor. The call that takes them away is `destroy`.
    ~WorldCells3D();

    WorldCells3D(const WorldCells3D&) = delete;
    WorldCells3D& operator=(const WorldCells3D&) = delete;

    // Takes every node of the cells away with the root, unloads their asset groups and ends their lifetime, without an event. The cells that a listener or a later call of the app asks about are gone.
    void destroy();

    // The lifetime of the cells, which ends with `destroy`, or once a call finds that something else took the root away, such as the end of its world.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // Adds a cell, which the next update may load. Throws `std::invalid_argument` for a name that is empty or taken, a missing prefab, a prefab of 2D, empty bounds, a value out of its range, overrides of another shape and an asset group that is not defined, and `std::length_error` past `kMaxCells` cells.
    void add(Cell cell);

    // Takes a cell away with its nodes at once, without an event, and returns whether there was one.
    bool remove(std::string_view name);
    [[nodiscard]] bool contains(std::string_view name) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

    // The names of the cells, in the order they were added until one is removed, whose place the last one takes.
    [[nodiscard]] std::vector<std::string> getNames() const;

    // Starts what comes into reach of a viewer, nearest first, lets go what left the reach of them all, and moves the fades and the retries on by the seconds. The viewers are points in the space of the tree, such as the cameras of a split screen, and without any every cell starts to unload. Throws `std::invalid_argument` for a viewer that is not finite or negative seconds, and `std::logic_error` once the root is gone.
    void update(std::span<const math::Vec3> viewers, float deltaSeconds);

    // The state of a cell, and the root of its nodes while they stand, or an invalid node. Throws `std::invalid_argument` for a name that no cell has.
    [[nodiscard]] State getState(std::string_view name) const;
    [[nodiscard]] Node3D getNode(std::string_view name) const;

    // The changes that the next nodes of a cell take. Throws as `add` does, and as `getState` does.
    [[nodiscard]] const core::Json& getOverrides(std::string_view name) const;
    void setOverrides(std::string_view name, core::Json value);

    // Keeps what changed in the nodes that stand as the overrides of the cell, such as in a listener of `Unloading`, so its next nodes come back as these left. Throws `std::logic_error` for a cell whose nodes do not stand and for a prefab made in code, which has no file to compare the nodes with.
    void saveOverrides(std::string_view name);

    // How many cells are in a state.
    [[nodiscard]] std::size_t count(State state) const noexcept {
        return counts[static_cast<std::size_t>(state)];
    }

    // The share of the cells in reach of the viewers of the last update that stand or failed, 1 once none of them is awaited.
    [[nodiscard]] float getProgress() const noexcept;

    // Calls back once `getProgress` is 1, or at once when it is, such as for the `load` hook of a scene, unless the owner or the cells end first. The cells in reach go on loading without another update.
    void whenReady(ReadyCallback done, core::Lifetime owner = {});

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Changes the distances, the limits and the times, checked as the constructor checks them, while the parent stays the one that the cells have.
    void setOptions(const Options& value);

    // The node whose children are the places of the cells, which the app moves to move them all.
    [[nodiscard]] const Node3D& getRoot() const noexcept {
        return root;
    }

    // Emits every change of the state of a cell after it. A listener may add and remove cells and end them all.
    core::Signal<const Change&> stateChanged;

  private:
    // One prefab of a cell, its nodes or its far view, and whether the last update wants it to stand. The end of the lifetime of a build takes its nodes away.
    struct Part {
        enum class Stage : std::uint8_t {
            Absent,
            Building,
            Standing,
            Failed,
        };

        Stage stage = Stage::Absent;
        bool due = false;
        Node3D node{};
        std::unique_ptr<core::LifetimeSource> build{};
        float retry = 0.0F;
        std::string error{};
    };

    struct Entry {
        Cell cell{};

        // The bounds around the position of the cell on the axes of the root, and their distance to the nearest viewer of the last update.
        math::Box3D area{};
        float distance = std::numeric_limits<float>::infinity();
        State state = State::Unloaded;
        Part content{};
        Part far{};

        // The node in the place of the cell with its group of levels, and the node under it that holds the far view, while the cell holds anything.
        Node3D place{};
        Node3D farPlace{};
        nodes::Component levels{};

        // The seconds since the far view shows again in front of nodes that leave.
        float fade = 0.0F;
        bool holdsGroup = false;
    };

    static constexpr std::size_t kStates = 5;

    struct Waiting {
        ReadyCallback done{};
        core::Lifetime owner{};
    };

    // Marks that a call works on the cells, so what ends inside it leaves the conclusion to it.
    class WorkScope final {
      public:
        explicit WorkScope(bool& value) noexcept : working(value) {
            working = true;
        }
        ~WorkScope() {
            working = false;
        }

        WorkScope(const WorkScope&) = delete;
        WorkScope& operator=(const WorkScope&) = delete;

      private:
        bool& working;
    };

    static void checkOptions(const Options& value);
    static void checkCell(const Cell& cell);
    [[nodiscard]] Entry& require(std::string_view name) const;

    // Runs work on the cells, starts the loads that it left room for and then lets code of the app run: the listeners of the nodes, of the states and of what waits. The cells may be gone once it returns.
    void run(core::FunctionRef<void()> work);
    void conclude();

    // Measures the distance of the bounds of a cell to the nearest viewer.
    [[nodiscard]] float measure(const Entry& entry) const noexcept;

    // Where the cell stands from the root.
    [[nodiscard]] math::Vec3 getPlace(const Entry& entry) const noexcept {
        return (entry.cell.position - base).toVec3();
    }

    // Puts the root back near the origin that moved and the cells that stand at what is left of their places.
    void followOrigin(const OriginShift3D& shift);

    // Turns an offset of the tree to the axes of the root in 64 bits.
    [[nodiscard]] static math::DVec3 unturn(math::Quat rotation, math::DVec3 offset) noexcept;
    [[nodiscard]] bool isInReach(float distance, float reach, bool loaded) const noexcept;

    // Moves the parts of a cell on by the seconds, without starting a load.
    void advance(Entry& entry, float deltaSeconds);
    void advanceContent(Entry& entry, bool near, float deltaSeconds);
    void advanceFar(Entry& entry, bool near);
    void countDown(Part& part, bool wanted, float deltaSeconds);

    // Forgets the nodes that the app took out of the tree.
    void forgetLost(Entry& entry);

    // Starts the nearest parts that wait while fewer than `maxLoads` build, the far view of a cell before its nodes.
    void startLoads();
    void start(Entry& entry, bool far);
    void build(Entry& entry, bool far);
    void finish(Entry& entry, bool far, const core::Result<nodes::Node>& node);
    void fail(Entry& entry, bool far, const std::string& error);
    void giveUp(Part& part);

    // Makes the place of a cell and of its far view where they are missing, and takes them away once the cell holds nothing.
    void openPlace(Entry& entry);
    void closePlace(Entry& entry);
    void dropContent(Entry& entry);
    void releaseGroup(Entry& entry);

    // Lets the group of levels of a cell show its nodes, or holds it at the far view, and tells whether the far view shows.
    static void showContent(Entry& entry, bool value);
    [[nodiscard]] static bool showsFar(const Entry& entry);

    void setState(Entry& entry, State value, std::string error = {});
    [[nodiscard]] bool isReady() const noexcept;
    [[nodiscard]] std::vector<std::string> getFailures() const;

    nodes::NodesPlugin& plugin;
    assets::Manager& assets;
    std::weak_ptr<nodes::NodeTree> tree;
    Options options;
    Node3D root;

    // The point in the space of the cells that the root stands for, and where the root stood before the origin of the tree moves.
    math::DVec3 base;
    math::Vec3 heldPosition;

    // The `lodGroup3d` type of the last update, or null in an app without it.
    std::shared_ptr<const nodes::ComponentType> levelsType;

    // The builds of a cell refer to its entry, which keeps its place in memory, and the names lead to the places in the list.
    std::vector<std::unique_ptr<Entry>> entries;
    std::unordered_map<std::string, std::size_t> places;

    // How many cells hold each asset group.
    std::unordered_map<std::string, std::size_t> groupHolders;
    std::array<std::size_t, kStates> counts{};

    // The viewers of the last update in the space of the root.
    std::vector<math::Vec3> localViewers;
    std::size_t building = 0;
    std::size_t pending = 0;

    // What a call leaves for its conclusion: the nodes that go, the groups that nothing holds and the changes that the listeners hear.
    std::vector<Node3D> doomed;
    std::vector<std::string> released;
    std::vector<Change> changes;
    std::vector<Waiting> waiting;
    bool working = false;
    core::LifetimeSource lifetime;
    core::Connection shifting;
    core::Connection shifted;
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::WorldCells3D::State> : EnumTable<haylen::nodes3d::WorldCells3D::State> {
    static constexpr std::array<Entry, 5> kNames{{{"unloaded", Value::Unloaded}, {"loading", Value::Loading}, {"loaded", Value::Loaded}, {"unloading", Value::Unloading}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
