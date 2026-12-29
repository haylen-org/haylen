#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeEvent.hpp"

namespace haylen::core {
class FailureList;
class JobSystem;
} // namespace haylen::core

namespace haylen::nodes {

struct PrefabNode;

// A retained tree of nodes with what every dimension shares: the hierarchy, names and paths, tags, data, whether each node is on, the events of nodes, clones, the components of the nodes and the update of their world state. Nodes live in contiguous arrays and keep their places in the order of a walk from the roots. `nodes2d::NodeTree2D` and `nodes3d::NodeTree3D` derive from it and keep the transforms of their dimension in arrays of their own, by the same places. Only the subtrees under a node that changed compute their world state again, at the first read of world state or at `update`, which spreads large changes over the job system. A tree lives in a shared pointer, which its node handles watch.
class NodeTree : public std::enable_shared_from_this<NodeTree> {
  public:
    static constexpr std::size_t kMaxNodes = std::size_t{1} << 24U;

    // Updates of at least this many nodes run on the worker pool when `update` has a job system.
    static constexpr std::size_t kParallelNodes = 4096;

    // The tree in one step, which `save` copies and `restore` takes back, so the snapshots of a simulation hold the tree through a `core::StatePart`: every node in the order of a walk from the roots, with its slot, its generation, the slot of its parent or -1 at the roots, whether it is on, its name, the ids of its tags, its data, the entry of the prefab that it came from and the local state of its dimension, the components of the tree, and the slots that the tree gives the nodes it adds next.
    struct State {
        struct Entry {
            std::uint32_t index = 0;
            std::uint32_t generation = 0;
            std::int32_t parent = -1;
            bool enabled = true;
            std::string name{};
            core::Json data{};
            std::vector<std::uint32_t> tags{};
            std::shared_ptr<const PrefabNode> origin{};
        };

        // The space of a 3D tree: the place of its origin in the world, the key of the node that the origin follows, or 0 for none, and the distance and the step it follows with.
        struct Space {
            math::DVec3 origin{};
            std::uint64_t followed = 0;
            float distance = 0.0F;
            float step = 0.0F;
        };

        std::vector<Entry> nodes{};
        Space space{};

        // The local state of the dimension of each node in the order of `nodes`, the same count of words for every node, with floats as their bits.
        std::vector<std::uint32_t> local{};
        ComponentStore::State components{};

        // The generation of every slot that the tree used, the free slots in the order the tree takes them and the count of the slots that the tree used.
        std::vector<std::uint32_t> generations{};
        std::vector<std::int32_t> freeSlots{};
        std::size_t slots = 0;
    };

    // Keeps the children that join the tree from the listeners of their parents while it lives, so what builds many nodes at once finds them as it made them, before any code of the app reaches one. The tree outlives it.
    class HeldChildren final {
      public:
        explicit HeldChildren(NodeTree& tree) noexcept : nodes(tree), previous(std::exchange(tree.heldChildren, this)) {}
        ~HeldChildren() {
            end();
        }

        HeldChildren(const HeldChildren&) = delete;
        HeldChildren& operator=(const HeldChildren&) = delete;

        // Ends the hold and tells the listeners of each child that still lies under its parent, in the order in which they joined, besides the one that the caller tells of later.
        void announce(const Node& later = {});

        // Announces the children, and takes the root of what was built away again when a listener throws, so a build that fails leaves nothing in the tree.
        void complete(const Node& root);

      private:
        friend class NodeTree;

        void end() noexcept;

        NodeTree& nodes;
        HeldChildren* previous;
        std::vector<std::pair<Node, Node>> children;
        bool ended = false;
    };

    virtual ~NodeTree() = default;

    NodeTree(const NodeTree&) = delete;
    NodeTree& operator=(const NodeTree&) = delete;

    [[nodiscard]] virtual Dimension getDimension() const noexcept = 0;

    // A number that no other tree of the process shares, which with the key of a node tells the nodes of every tree apart.
    [[nodiscard]] std::uint64_t getKey() const noexcept {
        return key;
    }

    // Copies a node of this tree and its descendants under the parent, or at the root with an invalid parent, after the children the parent has: their names, local state, tags, data and components, not their listeners. The copy is made from the subtree as it was, so a parent inside the subtree works. The tree emits `cloned` for every node it copied, parents first.
    Node clone(const Node& source, const Node& parent);

    // Finds a node by a path of names from the roots separated by slashes, such as `tank/turret`, or returns an invalid node.
    [[nodiscard]] Node find(std::string_view path) const;
    [[nodiscard]] std::vector<Node> getRoots() const;

    // Returns every node with the tag, in no particular order.
    [[nodiscard]] std::vector<Node> findTagged(std::string_view tag) const;

    // Finds a node by the key of its handle, or returns an invalid node once that node is gone.
    [[nodiscard]] Node findByKey(std::uint64_t nodeKey) const;

    // Whether the key named a node of the tree that is gone, so what kept it tells that apart from a key that the tree never gave.
    [[nodiscard]] bool isGone(std::uint64_t nodeKey) const noexcept;

    // Returns the node that holds the slot, as `Node::getIndex` names it, or an invalid node for a slot that no node holds.
    [[nodiscard]] Node getNodeAt(std::uint32_t index) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return count;
    }

    // Destroys every node, and stops at a listener that throws, which keeps its node. The nodes that a listener adds meanwhile go too, without an event.
    void clear();

    // Destroys every node also when its listeners throw, whose failures join the list, such as for a world that goes.
    void clear(core::FailureList& failures);

    // Takes away a node with its descendants that no listener heard of, such as the nodes of a build that failed under `HeldChildren`, without an event.
    void discard(const Node& node);

    // Brings the world state of every node whose local state changed, and of its descendants, up to date. With a job system, an update of at least `kParallelNodes` nodes splits the subtrees that changed over the worker pool.
    void update(core::JobSystem* jobs = nullptr);

    // How many nodes the last update that had changes to apply computed again.
    [[nodiscard]] std::size_t getUpdatedCount() const noexcept {
        return updated;
    }

    // The slots of the nodes in the order of a walk from the roots, parents before their children and siblings in their order, and the end of the subtree that starts at each place of the order, as of the last update, for a part that walks every node, such as the drawer of 2D nodes.
    [[nodiscard]] std::span<const std::uint32_t> getOrder() const noexcept {
        return order;
    }
    [[nodiscard]] std::span<const std::uint32_t> getSubtreeEnds() const noexcept {
        return subtreeEnds;
    }

    // Copies the tree into the state of a step. Once the state grew to the size of the tree, it allocates nothing for a tree whose nodes kept their names, tags and data, unless a property of a component holds text or a list.
    void save(State& state) const;

    // Draws the nodes that ask for it with `interpolate` between the fixed steps, as `NodesPlugin` does for the trees that run: `beginStep` places every node where its local state says as a step begins, and `blendSteps` places the nodes that the last step moved at the share, from 0 to 1, of the way that the step moved them, before anything of the update runs.
    virtual void beginStep() = 0;
    virtual void blendSteps(float share) = 0;

    // Whether a node draws between two steps, so the next frame draws it farther on its way.
    [[nodiscard]] virtual bool isBlending() const noexcept = 0;

    // Takes the tree back to a state that `save` copied from it, so the steps after it play again with the same keys: the nodes that the state lacks go, deepest first, through the listeners of their going, the nodes that went since come back under their keys with their name, tags, data and the components of their types, and every node takes its parent, its place among its siblings, whether it is on and its local state, without events. Every component takes the values of its properties marked `serialize` where they differ, and a component that went, or whose place in its pool changed, comes back from the defaults of its type with those values, so a component whose state its values do not carry joins the snapshots through a part of its own. The data tables of Lua of the nodes that come back start empty. Throws `std::invalid_argument` for a state that this tree did not save, before it changes anything. A failure of a listener keeps no node and reaches the caller once the whole tree is back.
    void restore(const State& state);

    // The hash of the nodes, their components and the slots of the tree, which is the same on every platform for trees in the same state.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    // Starts or stops keeping the slots of the nodes whose world state an update computed again, which `takeMoved` hands out, for the one part that follows the nodes that move, such as the meshes of the nodes. A tree keeps none unless one part asks, so an update allocates nothing for them.
    void setTrackingMoves(bool value);

    // Moves the slots of the nodes whose world state changed since the last call into the list after what it holds, as `Node::getIndex` names them. A slot may repeat and may name a node that went since.
    void takeMoved(std::vector<std::uint32_t>& value);

    // A node whose position, whose rotation or both a call set, by its slot as `Node::getIndex` names it.
    struct Placed {
        std::uint32_t slot = 0;
        bool position = false;
        bool rotation = false;
    };

    // Starts or stops keeping the nodes whose place or turn a call set, which `takePlaced` hands out, for the one part that moves nodes by itself, such as the bodies of the nodes, and has to know when somebody else does. A move of a parent, of the origin or back to a saved state sets no place, and such a state also forgets the places set before it.
    void setTrackingPlaces(bool value);

    // Moves the nodes that a call placed since the last one into the list after what it holds. A slot may repeat and may name a node that went since.
    void takePlaced(std::vector<Placed>& value);

    // The components of the nodes of the tree.
    [[nodiscard]] ComponentStore& getComponents() noexcept {
        return components;
    }
    [[nodiscard]] const ComponentStore& getComponents() const noexcept {
        return components;
    }

    // How the components of the tree run while the game is paused, as `Inherit` resolves to `Pausable`.
    [[nodiscard]] core::ProcessMode getProcessMode() const noexcept {
        return processMode;
    }
    void setProcessMode(core::ProcessMode value) noexcept {
        processMode = value;
    }

    // Calls the slot on every event of the kind for the node, until the connection ends or the node goes.
    core::Connection on(const Node& node, NodeEvent event, core::Signal<const Node&>::Slot slot, core::Signal<const Node&>::Options options = {});

    // Emits every node right before it goes, descendants before their parents, before the listeners of the node hear it. A node that a listener adds to nodes on their way out goes with them without this event and without those of `on`.
    core::Signal<const Node&> destroyed;

    // Emits every node as it leaves its place, once every listener heard of it and its components are gone, so what keeps state for nodes by their key drops its own. A node that a listener kept by raising an error emits nothing. A slot neither throws nor changes the tree.
    core::Signal<const Node&> removed;

    // Emits every node that moved under another parent, after the move.
    core::Signal<const Node&> parentChanged;

    // Emits every node that turned on or off in the hierarchy.
    core::Signal<const Node&> enabledChanged;

    // Emits every node that a clone copied with its copy, parents before their children, once the whole copy is in the tree, so what keeps state for nodes copies its own.
    core::Signal<const Node&, const Node&> cloned;

  protected:
    friend class ComponentStore;
    friend class ContractPrefabKind;
    friend class Node;
    friend class NodeSerializer;
    friend class PrefabBuild;
    friend class PrefabLoader;

    static constexpr std::int32_t kNone = -1;

    // The parts of the properties of a new node that every dimension has.
    struct CommonProperties {
        const std::string& name;
        bool enabled = true;
        std::span<const std::string> tags{};
        const core::Json& data;
        std::shared_ptr<const PrefabNode> origin{};
    };

    NodeTree() = default;

    // A node takes the slot at the index, whose state of the dimension starts from its defaults, growing the arrays of the dimension to hold it.
    virtual void resetSlot(std::uint32_t index) = 0;

    // Gives the copy the local state of the dimension of the source.
    virtual void copySlot(std::uint32_t source, std::uint32_t copy) = 0;

    // Moves the node under the parent through `relink`, keeping its place in the world when `keepWorld` asks for it, or throws before it moves anything when the parent cannot hold that place.
    virtual void moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) = 0;

    // Computes the world state of the dimension for the nodes of the order from `begin` to `end`, a whole subtree or the root of one, whose parents are up to date.
    virtual void updateRange(std::size_t begin, std::size_t end) noexcept = 0;

    // Computes the world state of the node from its local state and the world state of its parent.
    virtual void updateNode(std::uint32_t index) noexcept = 0;

    // The keys of a description of a node, as `NodeSerializer` reads and writes it, that hold the local state of the dimension.
    [[nodiscard]] virtual std::span<const std::string_view> getLocalKeys() const noexcept = 0;

    // Checks the keys of the local state of the dimension in the description of the node at the path, and throws `std::invalid_argument` naming the node and the key for a value of another shape.
    virtual void checkLocal(const core::Json& description, std::string_view path) const = 0;

    // Gives the new node at the index the local state of a description that `checkLocal` accepted.
    virtual void readLocal(std::uint32_t index, const core::Json& description) = 0;

    // Writes the local state of the node into its description, leaving out the values that equal those of the base, a description that `checkLocal` accepted whose missing keys stand for their defaults.
    virtual void writeLocal(std::uint32_t index, core::Json& description, const core::Json& base) const = 0;

    // The most words of 32 bits that the local state of the dimension of one node takes in a saved state.
    static constexpr std::size_t kMaxLocalWords = 16;

    // The words of 32 bits that the local state of the dimension of one node takes in a saved state, at most `kMaxLocalWords`.
    [[nodiscard]] virtual std::size_t getLocalStateSize() const noexcept = 0;

    // Writes the local state of the dimension of the node into its words, with floats as their bits.
    virtual void saveLocal(std::uint32_t index, std::span<std::uint32_t> words) const noexcept = 0;

    // Gives the node the local state of its words, and returns whether it changed.
    virtual bool restoreLocal(std::uint32_t index, std::span<const std::uint32_t> words) = 0;

    // The place in the world that the zero of the tree stands for, which only the origin of a 3D tree moves away from zero.
    [[nodiscard]] virtual math::DVec3 getSpaceOrigin() const noexcept {
        return {};
    }

    // Moves a new node, whose description holds its position in the space around the given origin, to the space of the tree, whose origin may have moved since a build over frames was asked for.
    virtual void moveFromOrigin(std::uint32_t, const math::DVec3&) {}

    // Writes what the dimension keeps for the whole tree into a state, takes it back once every node has its local state, and mixes it into the hash of the tree. A dimension that keeps nothing does nothing.
    virtual void saveTree(State&) const {}
    virtual void restoreTree(const State&) {}
    virtual void mixTree(core::Fnv1a<std::uint64_t>&) const noexcept {}

    // Throws `std::logic_error` when another thread than the one of the frames changes the tree, before it reads anything of it.
    static void checkThread() {
        core::FrameThread::check("The nodes of a scene change");
    }

    // The node that the refusal of a value names: a node of the tree, or the one that joins under it, or at the root for `kNone`, with the name.
    struct Subject {
        std::int32_t node = kNone;
        const std::string* added = nullptr;
    };

    // Refuse a value that no node can hold where it is written, so it never fails later in a stage of the frame, far from what wrote it. They throw `std::invalid_argument` with a sentence that names the node by its path, the property and the value.
    void requireFinite(const Subject& subject, std::string_view property, float value) const {
        if (!std::isfinite(value)) {
            refuse(subject, property, "a finite number", std::span(&value, 1));
        }
    }
    void requireFinite(const Subject& subject, std::string_view property, math::Vec2 value) const {
        if (!value.isFinite()) {
            refuse(subject, property, "finite numbers", std::array{value.x, value.y});
        }
    }
    void requireFinite(const Subject& subject, std::string_view property, math::Vec3 value) const {
        if (!value.isFinite()) {
            refuse(subject, property, "finite numbers", std::array{value.x, value.y, value.z});
        }
    }
    void requireFinite(const Subject& subject, std::string_view property, const math::Color& value) const {
        if (!value.isFinite()) {
            refuse(subject, property, "a color of finite numbers", std::array{value.r, value.g, value.b, value.a});
        }
    }
    [[noreturn]] void refuse(const Subject& subject, std::string_view property, std::string_view wanted, std::span<const float> given) const;

    // The names of the node and of the nodes above it, from the root down.
    [[nodiscard]] std::string getPath(std::int32_t index) const;

    // Marks that the local state of the node changed, so its subtree computes its world state again.
    void markChanged(std::uint32_t index);

    // Marks a node whose place or turn a call set.
    void markPlaced(const Placed& node);

    // Brings the world state of the changed subtrees up to date, on the job system when there is one and the subtrees are large.
    void refresh(core::JobSystem* jobs);

    // Brings the world state of one node up to date through the changed nodes above it alone, so code that adds nodes and reads each one at once never walks the whole tree for each. Once such reads computed as many nodes as the tree holds, the next one brings the whole tree up to date.
    void refreshNode(std::uint32_t index);

    // Adds a node under the parent, or at the root for `kNone`, after the children the parent has, and returns its index, whose state of the dimension the caller then sets. Throws `std::length_error` past `kMaxNodes` nodes.
    std::uint32_t insert(std::int32_t parent, const CommonProperties& properties);

    // Moves the node out of its parent and under the new parent, after its children.
    void relink(std::uint32_t index, std::int32_t parent);

    // The entry of the prefab that the node came from, which its clones and the saved states of the tree keep.
    [[nodiscard]] const std::shared_ptr<const PrefabNode>& getOrigin(std::uint32_t index) const noexcept {
        return details[index].origin;
    }
    void setOrigin(std::uint32_t index, std::shared_ptr<const PrefabNode> value) noexcept {
        details[index].origin = std::move(value);
    }

    // Tells the listeners of the parent that a child joined, or keeps it for the `HeldChildren` of the tree.
    void announceChild(const Node& parent, const Node& child);

    // Returns the index of a live node of this tree, and throws for a destroyed one.
    [[nodiscard]] std::uint32_t check(const Node& node) const;

    // Checks a node whose handle just led to this tree, which every read and write of a node does.
    void checkAlive(const Node& node) const;
    [[nodiscard]] Node handle(std::int32_t index) const;
    [[nodiscard]] bool holds(std::size_t slot, std::uint32_t generation) const noexcept;
    [[nodiscard]] bool isAlive(std::uint32_t index) const noexcept {
        return links[index].alive;
    }
    [[nodiscard]] bool isEnabledAt(std::int32_t index) const noexcept;
    [[nodiscard]] std::uint32_t getGeneration(std::uint32_t index) const noexcept {
        return links[index].generation;
    }

    // Walks the roots and their descendants into the order once the hierarchy changed.
    void updateOrder();

    // The parent of every slot, `kNone` at the roots, and whether each node is on itself, read by the updates of the dimensions.
    std::vector<std::int32_t> parents;
    std::vector<std::uint8_t> enabled;

    // The slots in the order of a walk from the roots, the end of the subtree that starts at each place of the order, and the place of each slot.
    std::vector<std::uint32_t> order;
    std::vector<std::uint32_t> subtreeEnds;
    std::vector<std::uint32_t> places;

    // The hierarchy changed since the order was walked.
    bool orderChanged = false;

  private:
    // The links of a node among its siblings and children, its generation and whether a node holds the slot.
    struct Link {
        std::int32_t firstChild = kNone;
        std::int32_t lastChild = kNone;
        std::int32_t next = kNone;
        std::int32_t previous = kNone;
        std::uint32_t generation = 1;
        bool alive = false;

        // The place of the node among all that joined the tree, from 1, or 0 for one that a restore brought back.
        std::uint64_t joined = 0;
    };

    // The state of a node that no update reads.
    struct Detail {
        std::string name{};
        core::Json data{};

        // The entry of the prefab that the node came from, or null for a node that no prefab built.
        std::shared_ptr<const PrefabNode> origin{};

        // The tags of the node, each with the place of the node among the members of the tag.
        std::vector<std::pair<std::uint32_t, std::uint32_t>> tags{};
    };

    static constexpr std::size_t kEvents = 5;

    // The place of a slot that no node of a restored state holds.
    static constexpr std::uint32_t kAbsent = std::numeric_limits<std::uint32_t>::max();

    // Pieces of at least this many nodes each update as one job.
    static constexpr std::size_t kParallelGrain = 1024;

    // Below one changed node in this many, the update sorts the changed nodes instead of scanning the whole order for them.
    static constexpr std::size_t kScanShare = 32;

    // A run of the order that updates as one piece: a whole subtree, whose root takes its parent from outside the run.
    struct Range {
        std::size_t begin = 0;
        std::size_t end = 0;
    };

    // A node that a clone copies, with the place of the copy of its parent among the copies, or none for the root of the copy.
    struct Copy {
        std::uint32_t source = 0;
        std::int32_t parent = kNone;
    };

    // The listeners of one node, one signal for each event, which an emit holds while it runs, so a listener may destroy the node.
    struct Watchers {
        std::array<core::Signal<const Node&>, kEvents> signals;

        // Whether the listeners hear right now that the node goes, which one of them that destroys the node never makes them hear again.
        bool leaving = false;
    };

    // Marks the listeners of a node that goes while they hear of it, even when one of them throws, which keeps the node with its listeners.
    class LeavingScope final {
      public:
        explicit LeavingScope(Watchers& held) noexcept : watchers(held) {
            watchers.leaving = true;
        }
        ~LeavingScope() {
            watchers.leaving = false;
        }

        LeavingScope(const LeavingScope&) = delete;
        LeavingScope& operator=(const LeavingScope&) = delete;

      private:
        Watchers& watchers;
    };

    // The nodes on their way out, each with the generation it had and whether its listeners heard of it, deepest last.
    struct Releasing {
        std::int32_t index = 0;
        std::uint32_t generation = 0;
        bool announced = false;
    };

    // Drops the entries a walk pushed when it ends, even when a listener throws, so a walk that a listener starts inside another one works above its entries.
    template <typename T> class StackScope final {
      public:
        StackScope(std::vector<T>& stack, std::size_t size) noexcept : entries(stack), base(size) {}
        ~StackScope() {
            entries.resize(base);
        }

        StackScope(const StackScope&) = delete;
        StackScope& operator=(const StackScope&) = delete;

      private:
        std::vector<T>& entries;
        std::size_t base;
    };

    // Hashes tags as views, so a lookup never builds a string.
    struct NameHash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(std::string_view name) const noexcept {
            return std::hash<std::string_view>{}(name);
        }
    };

    // Mixes the data of a node into a hash, objects in the order of their keys.
    static void mixData(core::Fnv1a<std::uint64_t>& hash, const core::Json& value);

    // Returns the node after the node in the order of a walk from the roots, or `kNone` after the last, without a stack.
    [[nodiscard]] std::int32_t walkAfter(std::int32_t index) const noexcept;

    // Whether the node at the slot is a node of the state that `restore` takes back, by the place of each slot among the nodes of the state.
    [[nodiscard]] bool isRestored(const State& state, std::size_t slot) const noexcept;

    // Finds the place of each slot among the nodes of the state, and throws `std::invalid_argument` for a state that does not fit this tree, before `restore` changes anything.
    void prepareRestore(const State& state);

    // Takes back the nodes, the slots and the hierarchy of the state, which `restore` then gives their details, local state and components.
    void restoreNodes(const State& state, core::FailureList& failures);

    [[nodiscard]] std::int32_t allocate();
    void link(std::int32_t index, std::int32_t parent);
    void unlink(std::int32_t index) noexcept;

    // Destroys the node with its descendants. The listeners hear of the nodes that joined the tree up to the given place, so what they add to nodes on their way out never makes them add more. A listener that throws ends the walk and keeps its node, unless a list takes its failure.
    void release(std::int32_t index, std::uint64_t lastJoined, core::FailureList* failures = nullptr);
    void announce(std::int32_t index, std::uint32_t generation, bool heard, core::FailureList* failures);
    void recycle(std::int32_t index);
    void setParent(std::uint32_t index, std::int32_t parent, bool keepWorld);
    void setEnabled(std::uint32_t index, bool value);
    void addTag(std::uint32_t index, std::string_view tag);
    void addTagId(std::uint32_t index, std::uint32_t id);
    void restoreTags(std::uint32_t index, std::span<const std::uint32_t> ids);
    void removeTag(std::uint32_t index, std::string_view tag);
    void removeTagId(std::uint32_t index, std::uint32_t id) noexcept;
    void dropTags(std::uint32_t index) noexcept;
    [[nodiscard]] bool hasTag(std::uint32_t index, std::string_view tag) const;
    [[nodiscard]] std::vector<std::string> getTags(std::uint32_t index) const;

    // Returns the last child of a parent, or the last root for an invalid one, or an invalid node where there is none.
    [[nodiscard]] Node getLastChild(const Node& parent) const;

    // Returns the children that joined a parent, or the roots for an invalid one, after the child that was its last, in their order: every child for an invalid one, and none for a child that left.
    [[nodiscard]] std::vector<Node> getChildrenAfter(const Node& parent, const Node& last) const;
    [[nodiscard]] std::int32_t findChild(std::int32_t parent, std::string_view name) const;
    [[nodiscard]] std::int32_t findPath(std::int32_t from, std::string_view path) const;

    // Calls the listeners of the node with the key for the event with the subject, and keeps them alive while they run. The key names the node as it was before a listener could change the tree, so a node that went and a slot that a new node took hear nothing.
    void notify(std::uint64_t nodeKey, NodeEvent event, const Node& subject, core::FailureList* failures = nullptr);

    // Emits the signal with the node, stopping at a slot that throws, or calling every slot when a list takes the failures.
    static void tell(core::Signal<const Node&>& signal, const Node& node, core::FailureList* failures);

    // Rests or runs the components of the nodes of the subtree that the hierarchy turned on or off, which are the nodes that are on themselves under nodes that are, and adds the nodes to `announcing`.
    void turnSubtree(std::uint32_t index);

    // Tells the nodes that `turnSubtree` added from the given place on.
    void announceEnabled(std::size_t base);

    // Finds the subtrees that hold changes, each from the highest node that changed, and clears the marks of their nodes.
    void collectRanges();

    // Splits the ranges into pieces of at most the grain, updating the root of each range it splits, and gathers the pieces into chunks of about the grain.
    void splitRanges();

    static inline std::atomic<std::uint64_t> nextKey{1};

    std::uint64_t key = nextKey.fetch_add(1, std::memory_order_relaxed);
    std::vector<Link> links;
    std::vector<Detail> details;
    std::vector<std::int32_t> freeSlots;

    // The slots that the tree used, which a restore takes back below the size of the arrays, so the next node that needs a new slot takes the one it took in the step.
    std::size_t slotCount = 0;

    // How many nodes ever joined the tree.
    std::uint64_t joinedCount = 0;

    // The place of each slot among the nodes of the state that a restore takes back, or `kAbsent` for a slot that no node of the state holds.
    std::vector<std::uint32_t> restoring;
    std::vector<std::int32_t> walk;
    std::unordered_map<std::uint64_t, std::shared_ptr<Watchers>> watchers;

    // What keeps the children that join from their listeners now, or null.
    HeldChildren* heldChildren = nullptr;

    // The tags by name, the name of each tag and the slots of the nodes of each tag.
    std::unordered_map<std::string, std::uint32_t, NameHash, std::equal_to<>> tagIds;
    std::vector<std::string> tagNames;
    std::vector<std::vector<std::uint32_t>> tagMembers;

    std::vector<Releasing> releasing;
    std::vector<Node> announcing;

    // Whether the local state of each slot changed since the last update, the slots that changed, which may repeat and may name slots that went since, and the places and ranges an update works through.
    std::vector<std::uint8_t> changed;
    std::vector<std::uint32_t> dirty;
    std::vector<std::uint32_t> dirtyPlaces;
    std::vector<Range> ranges;
    std::vector<Range> pieces;
    std::vector<Range> chunks;
    std::size_t updated = 0;

    // The nodes from a node that is read up to its root, and how many nodes such reads computed since the whole tree was up to date.
    std::vector<std::uint32_t> chain;
    std::size_t chained = 0;
    std::vector<std::uint32_t> moved;
    bool trackingMoves = false;
    std::vector<Placed> placed;
    bool trackingPlaces = false;
    std::int32_t firstRoot = kNone;
    std::int32_t lastRoot = kNone;
    std::size_t count = 0;
    core::ProcessMode processMode = core::ProcessMode::Inherit;

    // Last, so the components go first when the tree goes.
    ComponentStore components{*this};
};

} // namespace haylen::nodes
