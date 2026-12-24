#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/World.hpp"
#include "nodes/ComponentBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes {

// The parts of the trees and nodes of Lua that both dimensions share: the trees of the state, the data tables and the listeners of nodes, and the members of every tree and node, which the module of each dimension adds to its classes next to its own.
class NodeBinding final {
  public:
    // What `tree:on` listens to.
    enum class TreeEvent : std::uint8_t {
        Destroyed,
    };

    // How the module of a dimension pushes and finds the userdata of its nodes and trees, which it hands over as it installs.
    struct Classes {
        void (*emplaceTree)(lua_State* L, const std::shared_ptr<haylen::nodes::NodeTree>& tree);
        void (*emplaceNode)(lua_State* L, const haylen::nodes::Node& node);
        haylen::nodes::Node* (*testNode)(lua_State* L, int index);
        haylen::nodes::NodeTree* (*testTree)(lua_State* L, int index);
    };

    // Builds a node of a dimension from the table of its properties at the index under the parent, or at the root for an invalid parent. It reads the keys of its dimension with `name`, `enabled` and `tags` and refuses any other key but those of `kAddedFields`.
    using Builder = haylen::nodes::Node (*)(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int table);

    // The keys of a table of properties that every dimension reads, and those that this class reads after the builder made the node.
    static constexpr std::array<std::string_view, 3> kCommonFields{"name", "enabled", "tags"};
    static constexpr std::array<std::string_view, 3> kAddedFields{"data", "components", "children"};

    // Takes the classes of a dimension and installs the registry of trees and the `Component` class once.
    static void install(lua_State* L, haylen::nodes::Dimension dimension, const Classes& classes);

    // Registers the tree whose userdata lies on top of the stack, so its nodes find it, the data tables of its nodes follow them and the copy of a node takes a copy of its table.
    static void addTree(lua_State* L, haylen::nodes::NodeTree& tree);

    // Pushes the tree of the dimension of the world at the index, which the world makes the first time it is asked for, with the one object that the tree has while the world holds it.
    static void pushWorldTree(lua_State* L, int world, haylen::nodes::Dimension dimension);

    // Builds a prefab at the root of the tree of its dimension of the world with `world:instantiate(prefab, {overrides = {x = 10}})`, whose overrides change its nodes as the keys of a node that names it do.
    static int worldInstantiate(lua_State* L);

    // Builds a prefab as `worldInstantiate` does, over frames, with `world:instantiateAsync(prefab, {overrides = {x = 10}, owner = self, cancel = cancellation})`, and returns the promise of its root.
    static int worldInstantiateAsync(lua_State* L);

    // Return the tree or the node of either dimension at the index, and throw `std::invalid_argument` for another value.
    [[nodiscard]] static haylen::nodes::NodeTree& checkTree(lua_State* L, int index);
    [[nodiscard]] static haylen::nodes::Node& checkNode(lua_State* L, int index);

    // Makes the part of the snapshots of the tree at the index, which keeps its states with the data tables of its nodes, for `snapshots.add`.
    [[nodiscard]] static std::unique_ptr<haylen::core::SnapshotPartProvider> makeSnapshotPart(lua_State* L, int index, std::string_view name);

    // Pushes the userdata of a node in the class of its dimension, or nil for a node that is gone.
    static void pushNode(lua_State* L, const haylen::nodes::Node& node);

    // Gives every node of the subtree whose data Lua read the data of its table, so a description holds what Lua changed.
    static void storeData(lua_State* L, const haylen::nodes::Node& root);

    // Builds the node of the table of properties at index 2 under the tree or the node at index 1, which must be of the dimension of the builder, with its data, components and children, and pushes it.
    static int add(lua_State* L, haylen::nodes::Dimension dimension, Builder builder);

    // Add the members that every tree and every node has to the class of a dimension.
    template <typename TreeType> static void addTreeMembers(lua::ClassBuilder<TreeType>& builder) {
        builder.function("find", &lua::Binding::native<&treeFind>).function("findByKey", &lua::Binding::native<&treeFindByKey>).function("roots", &lua::Binding::native<&treeRoots>).function("findTagged", &lua::Binding::native<&treeFindTagged>).function("load", &lua::Binding::native<&treeLoad>).function("instantiate", &lua::Binding::native<&treeInstantiate>).function("instantiateAsync", &lua::Binding::native<&treeInstantiateAsync>).function("update", &lua::Binding::native<&treeUpdate>).function("clear", &lua::Binding::native<&treeClear>).property("key", &lua::Binding::native<&treeKey>).property("size", &lua::Binding::native<&treeSize>).property("updatedCount", &lua::Binding::native<&treeUpdatedCount>).property("componentCount", &lua::Binding::native<&treeComponentCount>).property("processMode", &lua::Binding::native<&treeGetProcessMode>, &lua::Binding::native<&treeSetProcessMode>).function("on", &lua::Binding::native<&treeOn>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<TreeType>>);
    }
    template <typename NodeType> static void addNodeMembers(lua::ClassBuilder<NodeType>& builder) {
        builder.property("name", &lua::Binding::native<&nodeGetName>, &lua::Binding::native<&nodeSetName>).property("enabled", &lua::Binding::native<&nodeGetEnabled>, &lua::Binding::native<&nodeSetEnabled>).property("parent", &lua::Binding::native<&nodeGetParent>).property("tags", &lua::Binding::native<&nodeTags>).property("data", &lua::Binding::native<&nodeData>).property("valid", &lua::Binding::native<&nodeValid>).property("key", &lua::Binding::native<&nodeKey>).property("path", &lua::Binding::native<&nodePath>).property("prefab", &lua::Binding::native<&nodePrefab>).property("childCount", &lua::Binding::native<&nodeChildCount>).property("worldEnabled", &lua::Binding::native<&nodeWorldEnabled>).function("find", &lua::Binding::native<&nodeFind>).function("children", &lua::Binding::native<&nodeChildren>).function("clone", &lua::Binding::native<&nodeClone>).function("reparent", &lua::Binding::native<&nodeReparent>).function("addTag", &lua::Binding::native<&nodeAddTag>).function("removeTag", &lua::Binding::native<&nodeRemoveTag>).function("hasTag", &lua::Binding::native<&nodeHasTag>).function("save", &lua::Binding::native<&nodeSave>).function("destroy", &lua::Binding::native<&nodeDestroy>).function("on", &lua::Binding::native<&nodeOn>).function("addComponent", &lua::Binding::native<&ComponentBinding::addComponent>).function("component", &lua::Binding::native<&ComponentBinding::component>).function("components", &lua::Binding::native<&ComponentBinding::components>).function("removeComponent", &lua::Binding::native<&ComponentBinding::removeComponent>).function("saveComponents", &lua::Binding::native<&ComponentBinding::saveComponents>).function("loadComponents", &lua::Binding::native<&ComponentBinding::loadComponents>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<NodeType>>);
    }

    // Points `calling` at the state of a Lua call that changes a tree while it lives, and back at the state before it.
    class CallScope final {
      public:
        explicit CallScope(lua_State* L) noexcept : previous(calling) {
            calling = L;
        }
        ~CallScope() {
            calling = previous;
        }

        CallScope(const CallScope&) = delete;
        CallScope& operator=(const CallScope&) = delete;

      private:
        lua_State* previous;
    };

    // The state of the Lua call that changes a tree, or null outside of any.
    [[nodiscard]] static lua_State* getCalling() noexcept {
        return calling;
    }

    // Reads the optional overrides of the options at the index, an object of the keys of a description.
    [[nodiscard]] static haylen::core::Json readOverrides(lua_State* L, int options);

    // Converts the overrides at the index, whose empty table is an object without a change.
    [[nodiscard]] static haylen::core::Json toOverrides(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 1> kParentFields{"parent"};
    static constexpr std::array<std::string_view, 2> kLoadFields{"parent", "onMissing"};
    static constexpr std::array<std::string_view, 3> kInstanceFields{"parent", "overrides", "onMissing"};
    static constexpr std::array<std::string_view, 2> kWorldInstanceFields{"overrides", "onMissing"};
    static constexpr std::string_view kEndedMessage = "The world, the parent or the root of the prefab went before all of its nodes stood.";

    // The keys of the trees among the parts of a world, in the order of `nodes::World::kDimensions`.
    static constexpr std::array<std::string_view, 2> kTreeParts{"tree2d", "tree3d"};
    static constexpr std::array<std::string_view, 1> kReparentFields{"keepWorld"};

    // The trees of the state by their address, held weakly, so a node that C++ hands out finds the userdata of its tree.
    static constexpr const char* kTrees = "haylen.nodeTrees";

    // The state of the Lua call that changes a tree, where the listeners that the change wakes run, so an error reaches the caller.
    inline static lua_State* calling = nullptr;

    // The classes of each dimension, by the dimension less two.
    inline static std::array<Classes, 2> classes{};

    [[nodiscard]] static const Classes& getClasses(haylen::nodes::Dimension dimension) noexcept;
    [[nodiscard]] static haylen::nodes::NodeTree* testTree(lua_State* L, int index);

    // Pushes the userdata of a tree, and returns `false` without pushing when the state holds none for it.
    static bool pushTree(lua_State* L, const haylen::nodes::NodeTree* tree);
    static void pushNodes(lua_State* L, const std::vector<haylen::nodes::Node>& nodes);

    // Reads the optional parent of the options at the index, a node of the tree or `nil` for the root.
    [[nodiscard]] static haylen::nodes::Node readParent(lua_State* L, int options);

    // Reads the optional function `onMissing` of the options at the index, which the owner at its index keeps, or an owner index of 0 for none. It hears each change of a node that a prefab lacks as a table with `prefab`, `instance`, `path` and `changes`.
    [[nodiscard]] static haylen::nodes::MissingNode::Listener readMissing(lua_State* L, int options, int owner);
    static void pushMissing(lua_State* L, const haylen::nodes::MissingNode& missing);

    // Pushes the data tables of a tree, creating them when asked, and returns whether it pushed them.
    static bool pushDataTables(lua_State* L, const haylen::nodes::NodeTree* tree, bool create);
    static void forgetData(lua_State* L, const haylen::nodes::NodeTree* tree, std::uint64_t key);
    static void copyData(lua_State* L, const haylen::nodes::NodeTree* tree, std::uint64_t source, std::uint64_t copy);

    // Builds the node of a table of properties and its children, leaving the node on the stack.
    static haylen::nodes::Node addNode(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int properties, Builder builder, haylen::nodes::Node& built);

    // Calls a listener with a node: on the Lua call that changed the tree, so an error reaches its caller, or reported from the main thread.
    static void callListener(const lua::Owners::Function& function, lua_State* main, const haylen::nodes::Node& subject);

    static int treeFind(lua_State* L);
    static int treeFindByKey(lua_State* L);
    static int treeRoots(lua_State* L);
    static int treeFindTagged(lua_State* L);
    static int treeLoad(lua_State* L);
    static int treeInstantiate(lua_State* L);
    static int treeInstantiateAsync(lua_State* L);

    // Builds the prefab at the index 2 in the tree over frames, with the options at the index 3, and returns the promise of its root.
    static int instantiateAsync(lua_State* L, const std::shared_ptr<haylen::nodes::NodeTree>& tree, const haylen::nodes::Node& parent, std::string_view function);
    static int treeUpdate(lua_State* L);
    static int treeClear(lua_State* L);
    static int treeKey(lua_State* L);
    static int treeSize(lua_State* L);
    static int treeUpdatedCount(lua_State* L);
    static int treeComponentCount(lua_State* L);
    static int treeGetProcessMode(lua_State* L);
    static int treeSetProcessMode(lua_State* L);
    static int treeOn(lua_State* L);

    static int nodeGetName(lua_State* L);
    static int nodeSetName(lua_State* L);
    static int nodeGetEnabled(lua_State* L);
    static int nodeSetEnabled(lua_State* L);
    static int nodeGetParent(lua_State* L);
    static int nodeTags(lua_State* L);
    static int nodeData(lua_State* L);
    static int nodeValid(lua_State* L);
    static int nodeKey(lua_State* L);
    static int nodePath(lua_State* L);
    static int nodeChildCount(lua_State* L);
    static int nodeWorldEnabled(lua_State* L);
    static int nodeFind(lua_State* L);
    static int nodeChildren(lua_State* L);
    static int nodeClone(lua_State* L);
    static int nodeReparent(lua_State* L);
    static int nodeAddTag(lua_State* L);
    static int nodeRemoveTag(lua_State* L);
    static int nodeHasTag(lua_State* L);
    static int nodeSave(lua_State* L);
    static int nodePrefab(lua_State* L);
    static int nodeDestroy(lua_State* L);
    static int nodeOn(lua_State* L);
};

} // namespace haylen::lua::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::lua::nodes::NodeBinding::TreeEvent> : EnumTable<haylen::lua::nodes::NodeBinding::TreeEvent> {
    static constexpr std::array<Entry, 1> kNames{{{"destroyed", Value::Destroyed}}};
};

} // namespace haylen::core
