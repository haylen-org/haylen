#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/InplaceFunction.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::assets {
class AssetIds;
}

namespace haylen::nodes {

class NodeTree;

// The components of the nodes of one tree, one pool for each type that a node of the tree holds. A node holds at most one component of each type and of each group of types. Its components go with it, a clone of the node holds copies of them, and they rest while the node is off in the hierarchy.
class ComponentStore final {
  public:
    // The index of a node without a component in `Column::indices`.
    static constexpr std::uint32_t kAbsent = std::numeric_limits<std::uint32_t>::max();

    // The pool that keeps a component and the index of the component in it, which stays right until a component of the pool goes.
    struct Place {
        ComponentPool& pool;
        std::size_t index = 0;
    };

    // The components of one type for a part that walks the nodes of the tree, such as the drawer of 2D nodes: the pool, and the index of the component of each node in the pool by the index of the node, `kAbsent` for a node without one. The indices may end before the last node, whose nodes hold none.
    struct Column {
        ComponentPool& pool;
        std::span<const std::uint32_t> indices;
    };

    // The components of the tree in one step, which `NodeTree::save` copies and `NodeTree::restore` takes back: the type of each pool in the order of the pools, the slot of the node of each component in the order of its pool, and the values of its properties marked `serialize`, of its type and then of its bases.
    struct State {
        struct Pool {
            std::shared_ptr<const ComponentType> type{};
            std::size_t membersEnd = 0;
            std::size_t valuesEnd = 0;
        };

        std::vector<Pool> pools{};
        std::vector<std::uint32_t> members{};
        std::vector<core::Variant> values{};
    };

    explicit ComponentStore(NodeTree& owner) noexcept : tree(owner) {}

    ComponentStore(const ComponentStore&) = delete;
    ComponentStore& operator=(const ComponentStore&) = delete;

    // Adds a component of the type to a node of the tree with its options, an object of the values of properties marked `serialize` by their names. Throws `std::invalid_argument` for a type that the dimension of the tree does not take, a node that holds a component of the type or of its group already, an option that the type does not have and a value that its property refuses, and adds nothing then.
    void add(const Node& node, const std::shared_ptr<const ComponentType>& type, const core::Json& options);

    // Removes the component of the type from the node, or does nothing for a node without one.
    void remove(const Node& node, const ComponentType& type);

    // Removes every component of the type, such as when the type leaves the registry.
    void removeType(const ComponentType& type);

    [[nodiscard]] bool has(const Node& node, const ComponentType& type) const;

    // Calls the slot with the value of each event of the name that `emit` tells of the component of the type that the node holds, until the component goes. Throws `std::invalid_argument` for a node without one and for an event that the type does not name.
    core::Connection listen(const Node& node, const ComponentType& type, std::string_view event, ComponentEvents::Slot slot, ComponentEvents::Options options);

    // Calls every listener of an event of the component at once, which may change the tree, so `NodesPlugin::emit` keeps the events of a phase until its components ran. Throws as `listen` does, and what a listener throws once every one of them ran.
    void emit(const Node& node, const ComponentType& type, std::string_view event, const core::Variant& value);

    // Finds the component of the type that the node holds, so a type reaches the state of one component through its own pool, as a typed handle of the type does. Throws `std::invalid_argument` for a node without one.
    [[nodiscard]] Place locate(const Node& node, const ComponentType& type);

    // The components of the type in the tree, or null for a tree that never held one, so a type answers by the state of its own pool.
    [[nodiscard]] const ComponentPool* findComponents(const ComponentType& type) const noexcept;

    // Returns the types of the components of the node, in the order the tree first held each type.
    [[nodiscard]] std::vector<std::shared_ptr<const ComponentType>> getTypes(const Node& node) const;

    // Reads and writes a property of the component of the type that the node holds, by the property of its values. Throws `std::invalid_argument` for a node without one, a property that the values do not have and a value that the property refuses, and a write throws `std::logic_error` for a read-only property.
    [[nodiscard]] core::Variant get(const Node& node, const ComponentType& type, std::string_view property) const;
    void set(const Node& node, const ComponentType& type, std::string_view property, const core::Variant& value);

    // Returns the components of the node as an object of the options of each component by the name of its type, or the options of its component of one type, leaving out the options that hold the default of their property. An option of a property marked `asset` keeps the reference `id:<id>` of an asset that has an id, by the ids that `setAssetIds` names.
    [[nodiscard]] core::Json save(const Node& node) const;
    [[nodiscard]] core::Json save(const Node& node, const ComponentType& type) const;

    // Returns the options of the component of the type that differ from those of the base, an object of the options that another component of the type was made with, whose missing options hold the default of their property.
    [[nodiscard]] core::Json saveChanges(const Node& node, const ComponentType& type, const core::Json& base) const;

    // The ids of the assets of the package of the engine, which the trees of the worlds of an engine save by, or nothing for a tree that saves the paths of its assets as they are.
    void setAssetIds(const assets::AssetIds* value) noexcept {
        assetIds = value;
    }

    // Returns the reference that a saved node keeps for the path of an asset: `id:<id>` for an asset that has an id, by the ids that `setAssetIds` names, and the path otherwise.
    [[nodiscard]] std::string refer(std::string_view path) const;

    // Adds the components of an object that `save` wrote, whose types the registry names. Throws `std::invalid_argument` for a type that the registry lacks, before it adds anything.
    void load(const Node& node, const core::Json& components, const ComponentTypes& registry);

    // Runs every pool whose type runs in the phase, with the time of the phase, in the order the tree first held each type.
    void run(Phase phase, float deltaSeconds);

    // Runs the pool of one type in a phase that the type names, or does nothing for a tree without components of it. The nodes plugin runs the trees of the worlds type by type, in the order the types registered.
    void run(const ComponentType& type, Phase phase, float deltaSeconds);

    // Lets the pool of one type gather what its components ask before any tree runs the phase, as `ComponentPool::gatherQuestions` says, or does nothing for a tree without components of it.
    void gatherQuestions(const ComponentType& type, Phase phase, float deltaSeconds);

    // Whether a component of the tree moves by itself, as its pool answers.
    [[nodiscard]] bool isAnimating() const;

    // The number of components of every type, and of one type.
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t count(const ComponentType& type) const noexcept;

    // The types of the tree, in the order the tree first held each type, with the components of each, which stay right until a component is added or removed.
    [[nodiscard]] std::size_t getColumnCount() const noexcept {
        return pools.size();
    }
    [[nodiscard]] Column getColumn(std::size_t place) noexcept;

    // Keeps what ends a component that a pool took out by running the code of a plugin, such as the destruction of the values that the plugin made, until the store and the tree finished the removal, so that code may change the tree. The work never throws.
    void endLater(core::InplaceFunction<void()> ending);

    // Removes every component, which a tree does as it goes, before the arrays of its dimension.
    void clear() noexcept;

  private:
    friend class NodeTree;

    // The listeners of one event of a component, which an emit holds while they run, since one of them may remove the component.
    struct EventListeners {
        std::string event;
        std::shared_ptr<core::Signal<const core::Variant&>> signal;
    };

    // The components of one type: the pool with their state, and the node of each component, whether that node is on, and the index of the component of each node by the index of the node in the tree.
    struct Pool {
        std::shared_ptr<const ComponentType> type{};

        // The call that makes a component shares the pool, since the code of a plugin may take the type away meanwhile.
        std::shared_ptr<ComponentPool> components{};
        std::vector<Node> nodes{};
        std::vector<std::uint8_t> active{};
        std::vector<std::uint32_t> indices{};

        // The listeners of the components that something listens to, by the index of the node in the tree.
        std::unordered_map<std::uint32_t, std::vector<EventListeners>> listeners{};
    };

    [[nodiscard]] Pool* findPool(const ComponentType& type) noexcept;
    [[nodiscard]] const Pool* findPool(const ComponentType& type) const noexcept;
    [[nodiscard]] static std::uint32_t indexOf(const Pool& pool, const Node& node) noexcept;
    [[nodiscard]] std::size_t place(const Pool& pool, const Node& node) const;
    [[nodiscard]] const Pool& requirePool(const Node& node, const ComponentType& type) const;
    static void run(Pool& pool, Phase phase, float deltaSeconds);
    void track(Pool& pool, const Node& node);

    // Makes a component of the node at the end of the pool of its type with the function and tracks it, and returns whether the node took it. The code of a plugin that makes it may take away the type or the node or give the node a component of the type, and the one it made then ends.
    template <typename Make> [[nodiscard]] bool join(const Node& node, const std::shared_ptr<const ComponentType>& type, Make&& make);
    void removeAt(Pool& pool, std::size_t index);

    // Runs what `endLater` kept, the newest first, which may remove more components and nodes.
    void runEndings() noexcept;

    // Finds the component of the type that a node holds now, or nothing for a node that went or holds none.
    [[nodiscard]] std::optional<Place> findPlace(const Node& node, const ComponentType& type);

    // Finds the component that a node takes now, whose place the setters of its type may change, and throws when one of them removed it.
    [[nodiscard]] Place locateNew(const Node& node, const ComponentType& type);

    // Writes the options into the values of the component that a node takes now.
    void writeOptions(const Node& node, const ComponentType& type, const core::Json& options);

    // Calls the visitor with every property marked `serialize` of the values of a type and then of its bases, in a fixed order.
    template <typename Visitor> static void visitOptions(const core::TypeDescriptor& values, Visitor&& visitor) {
        for (const core::TypeDescriptor* owner = &values; owner != nullptr; owner = owner->getBase()) {
            for (const core::TypeDescriptor::Property& property : owner->getProperties()) {
                if (property.getFlags().serialize) {
                    visitor(property);
                }
            }
        }
    }

    // The tree calls these to save its components in the state of a step, to take them back and to mix them into its hash.
    void saveState(State& state) const;
    void restoreState(const State& state);
    void mixState(core::Fnv1a<std::uint64_t>& hash) const;

    // Whether the pools of a state end in order within its lists, each with the values of every property marked `serialize` of its type for each of its components.
    [[nodiscard]] static bool isWhole(const State& state);

    // Gives the pool at the place the components of the nodes of the step in their order, and the values of the step where they differ. Throws `std::logic_error` when the code of a plugin that makes or changes a component takes components of the pool away or adds some meanwhile.
    void restorePool(std::size_t place, std::span<const std::uint32_t> members, std::span<const core::Variant> saved);

    // Returns the pool at the place that a restore fills, and throws unless it still holds the type and that many components.
    [[nodiscard]] Pool& requireRestored(std::size_t place, const ComponentType& type, std::size_t count);

    // Tells the component of the type that it leaves the node, or does nothing for a node that went or holds none.
    void leave(const Node& node, const ComponentType& type);

    // Tells every component of the node that it leaves, before the node goes.
    void leaveNode(const Node& node);

    // The tree calls these as its nodes go, are copied and turn on or off.
    void removeNode(const Node& node);
    void copyNode(const Node& source, const Node& copy);
    void setActive(const Node& node, bool value);

    NodeTree& tree;

    // A pool stays in its place as others join, since the code of a plugin that makes or changes a component may add one of a type that the tree did not hold yet.
    std::deque<Pool> pools;
    std::vector<core::InplaceFunction<void()>> endings;
    const assets::AssetIds* assetIds = nullptr;
};

} // namespace haylen::nodes
