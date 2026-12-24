#include "nodes/NodeBinding.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "nodes/NodesBinding.hpp"
#include "nodes/ScriptedTreePart.hpp"
#include "nodes/WorldBinding.hpp"

namespace haylen::lua::nodes {

using haylen::nodes::Node;
using haylen::nodes::NodeTree;

void NodeBinding::install(lua_State* L, haylen::nodes::Dimension dimension, const Classes& dimensionClasses) {
    classes[static_cast<std::size_t>(dimension) - 2] = dimensionClasses;
    ComponentBinding::install(L);
    lua::Owners::pushWeakTable(L, kTrees, "v");
    lua_pop(L, 1);
}

const NodeBinding::Classes& NodeBinding::getClasses(haylen::nodes::Dimension dimension) noexcept {
    return classes[static_cast<std::size_t>(dimension) - 2];
}

// The tree keeps the data tables of its nodes in its user value, forgets the table of a node once every listener heard that it goes and gives the copy of a node a copy of its table.
void NodeBinding::addTree(lua_State* L, NodeTree& tree) {
    const NodeTree* raw = &tree;
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    tree.removed.connect([raw, main](const Node& node) {
        forgetData(calling != nullptr ? calling : main, raw, node.getKey());
    });
    tree.cloned.connect([raw, main](const Node& source, const Node& copy) {
        copyData(calling != nullptr ? calling : main, raw, source.getKey(), copy.getKey());
    });
    // clang-format on
    lua_getfield(L, LUA_REGISTRYINDEX, kTrees);
    lua_pushvalue(L, -2);
    lua_rawsetp(L, -2, raw);
    lua_pop(L, 1);
}

NodeTree* NodeBinding::testTree(lua_State* L, int index) {
    for (const Classes& dimension : classes) {
        NodeTree* tree = dimension.testTree != nullptr ? dimension.testTree(L, index) : nullptr;
        if (tree != nullptr) {
            return tree;
        }
    }

    return nullptr;
}

NodeTree& NodeBinding::checkTree(lua_State* L, int index) {
    NodeTree* tree = testTree(L, index);
    if (tree == nullptr) {
        throw std::invalid_argument(std::string("This call needs a tree of nodes where it got a ") + luaL_typename(L, index) + ".");
    }

    return *tree;
}

Node& NodeBinding::checkNode(lua_State* L, int index) {
    for (const Classes& dimension : classes) {
        Node* node = dimension.testNode != nullptr ? dimension.testNode(L, index) : nullptr;
        if (node != nullptr) {
            return *node;
        }
    }

    throw std::invalid_argument(std::string("This call needs a node where it got a ") + luaL_typename(L, index) + ".");
}

bool NodeBinding::pushTree(lua_State* L, const NodeTree* tree) {
    lua_getfield(L, LUA_REGISTRYINDEX, kTrees);
    lua_rawgetp(L, -1, tree);
    lua_remove(L, -2);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return false;
    }

    return true;
}

// The data tables of the tree exist from here on, so the part keeps the one table that every later read of the data of a node fills. Every tree of Lua joins the registry as it is made, so its tables can always be made.
std::unique_ptr<haylen::core::SnapshotPartProvider> NodeBinding::makeSnapshotPart(lua_State* L, int index, std::string_view name) {
    const int tree = lua_absindex(L, index);
    static_cast<void>(pushDataTables(L, &checkTree(L, tree), true));
    std::unique_ptr<haylen::core::SnapshotPartProvider> part = std::make_unique<ScriptedTreePart>(L, tree, lua_gettop(L), name);
    lua_pop(L, 1);
    return part;
}

// A node keeps the userdata of its tree as its user value, where the tree keeps the data tables of its nodes.
void NodeBinding::pushNode(lua_State* L, const Node& node) {
    if (!node.isValid()) {
        lua_pushnil(L);
        return;
    }

    const NodeTree& tree = node.getTree();
    getClasses(tree.getDimension()).emplaceNode(L, node);
    if (pushTree(L, &tree)) {
        lua_setiuservalue(L, -2, 1);
    }
}

void NodeBinding::pushNodes(lua_State* L, const std::vector<Node>& nodes) {
    lua_createtable(L, static_cast<int>(nodes.size()), 0);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        pushNode(L, nodes[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

Node NodeBinding::readParent(lua_State* L, int options) {
    if (lua_isnoneornil(L, options)) {
        return {};
    }

    if (lua_getfield(L, options, "parent") == LUA_TNIL) {
        lua_pop(L, 1);
        return {};
    }

    const Node parent = checkNode(L, -1);
    lua_pop(L, 1);
    return parent;
}

bool NodeBinding::pushDataTables(lua_State* L, const NodeTree* tree, bool create) {
    if (!pushTree(L, tree)) {
        return false;
    }

    lua::Userdata::pushField(L, -1, "data");
    if (!lua_isnil(L, -1) || !create) {
        lua_remove(L, -2);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            return false;
        }

        return true;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua::Userdata::setField(L, -2, "data", -1);
    lua_remove(L, -2);
    return true;
}

void NodeBinding::forgetData(lua_State* L, const NodeTree* tree, std::uint64_t key) {
    if (!pushDataTables(L, tree, false)) {
        return;
    }

    lua_pushnil(L);
    lua_rawseti(L, -2, static_cast<lua_Integer>(key));
    lua_pop(L, 1);
}

// A copy takes a table of its own with the same keys and values, so the values themselves stay shared.
void NodeBinding::copyData(lua_State* L, const NodeTree* tree, std::uint64_t source, std::uint64_t copy) {
    if (!pushDataTables(L, tree, false)) {
        return;
    }

    const int tables = lua_gettop(L);
    if (lua_rawgeti(L, tables, static_cast<lua_Integer>(source)) != LUA_TTABLE) {
        lua_pop(L, 2);
        return;
    }

    const int original = lua_gettop(L);
    lua_newtable(L);
    const int copied = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, original) != 0) {
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_rawset(L, copied);
    }

    lua_rawseti(L, tables, static_cast<lua_Integer>(copy));
    lua_pop(L, 2);
}

// The subtree is walked without recursion, so a tree of any depth stores its data.
void NodeBinding::storeData(lua_State* L, const Node& root) {
    if (!pushDataTables(L, &root.getTree(), false)) {
        return;
    }

    const int tables = lua_gettop(L);
    std::vector<Node> pending{root};
    while (!pending.empty()) {
        Node node = std::move(pending.back());
        pending.pop_back();
        if (lua_rawgeti(L, tables, static_cast<lua_Integer>(node.getKey())) == LUA_TTABLE) {
            node.setData(lua::JsonConverter::read(L, -1));
        }

        lua_pop(L, 1);
        std::vector<Node> children = node.getChildren();
        pending.insert(pending.end(), children.begin(), children.end());
    }

    lua_pop(L, 1);
}

int NodeBinding::add(lua_State* L, haylen::nodes::Dimension dimension, Builder builder) {
    Node parent;
    NodeTree* tree = testTree(L, 1);
    if (tree == nullptr) {
        parent = checkNode(L, 1);
        tree = &parent.getTree();
    }

    if (tree->getDimension() != dimension) {
        throw std::invalid_argument("This \"add\" builds nodes of " + std::to_string(static_cast<int>(dimension)) + "D, so it needs a tree or a node of that dimension.");
    }

    // A node whose components or children fail goes with its whole subtree, so a failed call leaves the tree as it was.
    const CallScope scope(L);
    Node built;
    try {
        static_cast<void>(addNode(L, *tree, parent, 2, builder, built));
    } catch (...) {
        if (built.isValid()) {
            built.destroy();
        }

        throw;
    }

    return 1;
}

// The data of the table stays a Lua table, so it may hold any Lua value, while the components read their options as a saved description does. The node reaches `built` as soon as it is in the tree.
Node NodeBinding::addNode(lua_State* L, NodeTree& tree, const Node& parent, int properties, Builder builder, Node& built) {
    const int table = lua_absindex(L, properties);
    luaL_checktype(L, table, LUA_TTABLE);
    if (lua_getfield(L, table, "data") != LUA_TNIL) {
        lua::Table::requireType(L, "data", LUA_TTABLE);
    }

    lua_pop(L, 1);

    haylen::core::Json components = haylen::core::Json::object();
    if (lua_getfield(L, table, "components") != LUA_TNIL) {
        lua::Table::requireType(L, "components", LUA_TTABLE);
        const int types = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, types) != 0) {
            const std::shared_ptr<const haylen::nodes::ComponentType> type = ComponentBinding::checkType(L, -2);
            components[std::string(type->getName())] = ComponentBinding::readOptions(L, -1, *type);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);

    const Node node = builder(L, tree, parent, table);
    built = node;
    pushNode(L, node);
    tree.getComponents().load(node, components, lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getComponentTypes());

    if (lua_getfield(L, table, "data") != LUA_TNIL) {
        pushDataTables(L, &tree, true);
        lua_pushvalue(L, -2);
        lua_rawseti(L, -2, static_cast<lua_Integer>(node.getKey()));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, table, "children") != LUA_TNIL) {
        lua::Table::requireType(L, "children", LUA_TTABLE);
        const int children = lua_gettop(L);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, children));
        for (lua_Integer child = 1; child <= count; ++child) {
            lua_rawgeti(L, children, child);
            Node part;
            static_cast<void>(addNode(L, tree, node, -1, builder, part));
            lua_pop(L, 2);
        }
    }

    lua_pop(L, 1);
    return node;
}

// A listener that a Lua call wakes runs on that call, so its error reaches the caller, and any other runs reported from the main thread.
void NodeBinding::callListener(const lua::Owners::Function& function, lua_State* main, const Node& subject) {
    if (calling != nullptr) {
        if (function.push(calling)) {
            pushNode(calling, subject);
            lua_call(calling, 1, 0);
        }

        return;
    }

    // clang-format off
    lua::Runtime::runReporting(main, [&] {
        if (function.push(main)) {
            pushNode(main, subject);
            lua::Runtime::protectedCall(main, 1, 0);
        }
    });
    // clang-format on
}

int NodeBinding::treeFind(lua_State* L) {
    pushNode(L, checkTree(L, 1).find(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Finds a node with `findByKey(key)` by the key of its handle, or returns nil once that node is gone.
int NodeBinding::treeFindByKey(lua_State* L) {
    pushNode(L, checkTree(L, 1).findByKey(static_cast<std::uint64_t>(lua::Stack::read<lua_Integer>(L, 2))));
    return 1;
}

int NodeBinding::treeRoots(lua_State* L) {
    pushNodes(L, checkTree(L, 1).getRoots());
    return 1;
}

int NodeBinding::treeFindTagged(lua_State* L) {
    pushNodes(L, checkTree(L, 1).findTagged(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Builds a saved description with `load(description, {parent = node, onMissing = report})`, under the parent or at the root.
int NodeBinding::treeLoad(lua_State* L) {
    NodeTree& tree = checkTree(L, 1);
    const haylen::core::Json description = lua::JsonConverter::read(L, 2);
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kLoadFields});
    }

    const Node parent = readParent(L, 3);
    const haylen::nodes::MissingNode::Listener onMissing = readMissing(L, 3, 0);
    auto& nodes = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>();
    const CallScope scope(L);
    pushNode(L, haylen::nodes::NodeSerializer::load(tree, parent, description, nodes.getComponentTypes(), nodes.getPrefabKinds(), onMissing));
    return 1;
}

// Builds a prefab with `instantiate(prefab, {parent = node, overrides = {x = 10}, onMissing = function(missing) end})`, whose overrides change its nodes as the keys of a node that names it do.
int NodeBinding::treeInstantiate(lua_State* L) {
    NodeTree& tree = checkTree(L, 1);
    const haylen::nodes::Prefab& prefab = NodesBinding::checkPrefab(L, 2);
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kInstanceFields});
    }

    const haylen::core::Json overrides = readOverrides(L, 3);
    const Node parent = readParent(L, 3);
    const haylen::nodes::MissingNode::Listener onMissing = readMissing(L, 3, 0);
    auto& nodes = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>();
    const CallScope scope(L);
    pushNode(L, prefab.instantiate(tree, parent, overrides, nodes.getComponentTypes(), nodes.getPrefabKinds(), onMissing));
    return 1;
}

// The tree joins the parts of the world before its node is pushed, so the node finds the object of its tree.
int NodeBinding::worldInstantiate(lua_State* L) {
    haylen::nodes::World& world = WorldBinding::check(L, 1);
    const haylen::nodes::Prefab& prefab = NodesBinding::checkPrefab(L, 2);
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kWorldInstanceFields});
    }

    const haylen::core::Json overrides = readOverrides(L, 3);
    const haylen::nodes::MissingNode::Listener onMissing = readMissing(L, 3, 0);
    pushWorldTree(L, 1, prefab.getDimension());
    lua_pop(L, 1);
    const CallScope scope(L);
    pushNode(L, world.instantiate(prefab, overrides, onMissing));
    return 1;
}

// Builds a prefab over frames with `instantiateAsync(prefab, {parent = node, overrides = {x = 10}, onMissing = function(missing) end, owner = self, cancel = cancellation})`.
int NodeBinding::treeInstantiateAsync(lua_State* L) {
    const std::shared_ptr<NodeTree> tree = checkTree(L, 1).shared_from_this();
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kInstanceFields, lua::Promise::kTieOptions});
    }

    return instantiateAsync(L, tree, readParent(L, 3), "tree:instantiateAsync");
}

int NodeBinding::worldInstantiateAsync(lua_State* L) {
    haylen::nodes::World& world = WorldBinding::check(L, 1);
    const haylen::nodes::Dimension dimension = NodesBinding::checkPrefab(L, 2).getDimension();
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kWorldInstanceFields, lua::Promise::kTieOptions});
    }

    pushWorldTree(L, 1, dimension);
    lua_pop(L, 1);
    return instantiateAsync(L, world.getTree(dimension), {}, "world:instantiateAsync");
}

int NodeBinding::instantiateAsync(lua_State* L, const std::shared_ptr<NodeTree>& tree, const Node& parent, std::string_view function) {
    lua_settop(L, 3);
    std::shared_ptr<haylen::nodes::Prefab> prefab = lua::Userdata::checkShared<haylen::nodes::Prefab>(L, 2);
    haylen::core::Json overrides = readOverrides(L, 3);
    lua::Cancellation::check(L, 3);

    // The owner of the call keeps the function, so a function that refers to its owner never keeps it alive.
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 3, {kInstanceFields, lua::Promise::kTieOptions}));
    haylen::nodes::MissingNode::Listener onMissing = readMissing(L, 3, owner);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::nodes::NodesPlugin>().instantiateAsync(std::move(prefab), tree, {.parent = parent, .overrides = std::move(overrides), .owner = cancellation->getLifetime(), .onMissing = std::move(onMissing)}, [promise](const Node& root, const std::string& error) {
        if (!error.empty()) {
            promise.reject(error);
        } else if (!root.isValid()) {
            promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = std::string(kEndedMessage)});
        } else {
            promise.resolveWith([root](lua_State* state) { pushNode(state, root); });
        }
    });
    // clang-format on
    promise.tie(L, 3, function, [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

haylen::nodes::MissingNode::Listener NodeBinding::readMissing(lua_State* L, int options, int owner) {
    if (lua_isnoneornil(L, options)) {
        return {};
    }

    std::shared_ptr<lua::Owners::Function> function = lua::Owners::readFunction(L, options, "onMissing", owner);
    if (!function) {
        return {};
    }

    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    return [main, function = std::move(function)](const haylen::nodes::MissingNode& missing) {
        lua::Runtime::runReporting(main, [main, &function, &missing] {
            lua::Runtime::protectedRun(main, [&function, &missing](lua_State* state) {
                if (function->push(state)) {
                    pushMissing(state, missing);
                    lua_call(state, 1, 0);
                }
            });
        });
    };
    // clang-format on
}

void NodeBinding::pushMissing(lua_State* L, const haylen::nodes::MissingNode& missing) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, missing.prefab);
    lua_setfield(L, -2, "prefab");
    lua::Stack::push(L, missing.instance);
    lua_setfield(L, -2, "instance");
    lua::Stack::push(L, missing.path);
    lua_setfield(L, -2, "path");
    lua::JsonConverter::push(L, missing.changes);
    lua_setfield(L, -2, "changes");
}

haylen::core::Json NodeBinding::toOverrides(lua_State* L, int index) {
    haylen::core::Json overrides = lua::JsonConverter::read(L, index);
    return overrides.is_array() && overrides.empty() ? haylen::core::Json::object() : overrides;
}

haylen::core::Json NodeBinding::readOverrides(lua_State* L, int options) {
    if (lua_isnoneornil(L, options)) {
        return haylen::core::Json::object();
    }

    haylen::core::Json overrides = haylen::core::Json::object();
    if (lua_getfield(L, options, "overrides") != LUA_TNIL) {
        lua::Table::requireType(L, "overrides", LUA_TTABLE);
        overrides = toOverrides(L, -1);
    }

    lua_pop(L, 1);
    return overrides;
}

// The object of a tree of a world lives as long as the world holds the tree, so the data tables of its nodes last as long as its nodes.
void NodeBinding::pushWorldTree(lua_State* L, int world, haylen::nodes::Dimension dimension) {
    haylen::nodes::World& held = WorldBinding::check(L, world);
    const std::shared_ptr<NodeTree> tree = held.getTree(dimension);
    if (pushTree(L, tree.get())) {
        return;
    }

    getClasses(dimension).emplaceTree(L, tree);
    addTree(L, *tree);
    WorldBinding::keepPart(L, held, kTreeParts[static_cast<std::size_t>(dimension) - static_cast<std::size_t>(haylen::nodes::Dimension::TwoD)], -1);
}

int NodeBinding::treeUpdate(lua_State* L) {
    checkTree(L, 1).update(&lua::Runtime::getEngine(L).getJobs());
    return 0;
}

int NodeBinding::treeClear(lua_State* L) {
    NodeTree& tree = checkTree(L, 1);
    const CallScope scope(L);
    tree.clear();
    return 0;
}

int NodeBinding::treeKey(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkTree(L, 1).getKey()));
    return 1;
}

int NodeBinding::treeSize(lua_State* L) {
    lua::Stack::push(L, checkTree(L, 1).size());
    return 1;
}

int NodeBinding::treeUpdatedCount(lua_State* L) {
    lua::Stack::push(L, checkTree(L, 1).getUpdatedCount());
    return 1;
}

int NodeBinding::treeComponentCount(lua_State* L) {
    lua::Stack::push(L, checkTree(L, 1).getComponents().size());
    return 1;
}

int NodeBinding::treeGetProcessMode(lua_State* L) {
    lua::Stack::push(L, checkTree(L, 1).getProcessMode());
    return 1;
}

int NodeBinding::treeSetProcessMode(lua_State* L) {
    checkTree(L, 1).setProcessMode(lua::Stack::read<haylen::core::ProcessMode>(L, 3));
    return 0;
}

int NodeBinding::nodeGetName(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).getName());
    return 1;
}

int NodeBinding::nodeSetName(lua_State* L) {
    checkNode(L, 1).setName(lua::Stack::read<std::string>(L, 3));
    return 0;
}

int NodeBinding::nodeGetEnabled(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).isEnabled());
    return 1;
}

int NodeBinding::nodeSetEnabled(lua_State* L) {
    Node& node = checkNode(L, 1);
    const bool value = lua::Stack::read<bool>(L, 3);
    const CallScope scope(L);
    node.setEnabled(value);
    return 0;
}

int NodeBinding::nodeGetParent(lua_State* L) {
    pushNode(L, checkNode(L, 1).getParent());
    return 1;
}

int NodeBinding::nodeTags(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).getTags());
    return 1;
}

// The first read of the data of a node builds its table from the JSON data that C++ gave it, such as the data of a loaded description or the `extras` of a glTF node, and every later read returns that same table.
int NodeBinding::nodeData(lua_State* L) {
    const Node& node = checkNode(L, 1);
    const haylen::core::Json& data = node.getData();
    pushDataTables(L, &node.getTree(), true);
    if (lua_rawgeti(L, -1, static_cast<lua_Integer>(node.getKey())) != LUA_TNIL) {
        return 1;
    }

    lua_pop(L, 1);
    if (data.is_null()) {
        lua_newtable(L);
    } else if (data.is_object() || data.is_array()) {
        lua::JsonConverter::push(L, data);
    } else {
        throw std::runtime_error(std::format("The data of the node \"{}\" is a single value, so Lua reads it as a table only when it is a JSON object or array.", node.getPath()));
    }

    lua_pushvalue(L, -1);
    lua_rawseti(L, -3, static_cast<lua_Integer>(node.getKey()));
    return 1;
}

int NodeBinding::nodeValid(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).isValid());
    return 1;
}

int NodeBinding::nodeKey(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkNode(L, 1).getKey()));
    return 1;
}

int NodeBinding::nodePath(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).getPath());
    return 1;
}

int NodeBinding::nodeChildCount(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).getChildCount());
    return 1;
}

int NodeBinding::nodeWorldEnabled(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).isWorldEnabled());
    return 1;
}

int NodeBinding::nodeFind(lua_State* L) {
    pushNode(L, checkNode(L, 1).find(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int NodeBinding::nodeChildren(lua_State* L) {
    pushNodes(L, checkNode(L, 1).getChildren());
    return 1;
}

// Copies the node with `clone({parent = node})`, under its own parent unless the options name another, or the root with `parent = false`.
int NodeBinding::nodeClone(lua_State* L) {
    const Node& node = checkNode(L, 1);
    Node parent = node.getParent();
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kParentFields});
        const int type = lua_getfield(L, 2, "parent");
        if (type == LUA_TBOOLEAN && lua_toboolean(L, -1) == 0) {
            parent = Node{};
        } else if (type != LUA_TNIL) {
            parent = checkNode(L, -1);
        }

        lua_pop(L, 1);
    }

    const CallScope scope(L);
    pushNode(L, node.getTree().clone(node, parent));
    return 1;
}

// Moves the node with `reparent(parent, {keepWorld = true})`, to the root with a parent of `nil`.
int NodeBinding::nodeReparent(lua_State* L) {
    Node& node = checkNode(L, 1);
    const Node parent = lua_isnoneornil(L, 2) ? Node{} : checkNode(L, 2);
    bool keepWorld = false;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kReparentFields});
        fields.read("keepWorld", keepWorld);
    }

    const CallScope scope(L);
    node.setParent(parent, keepWorld);
    return 0;
}

int NodeBinding::nodeAddTag(lua_State* L) {
    checkNode(L, 1).addTag(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int NodeBinding::nodeRemoveTag(lua_State* L) {
    checkNode(L, 1).removeTag(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int NodeBinding::nodeHasTag(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).hasTag(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// The asset that the node is an instance of, or nil for any other node.
int NodeBinding::nodePrefab(lua_State* L) {
    const std::string path = checkNode(L, 1).getPrefab();
    if (path.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, path);
    }

    return 1;
}

// Describes the node and its descendants with their components and the data that Lua holds for them, in the format that `load` and prefabs read.
int NodeBinding::nodeSave(lua_State* L) {
    const Node& node = checkNode(L, 1);
    storeData(L, node);
    lua::JsonConverter::push(L, haylen::nodes::NodeSerializer::save(node));
    return 1;
}

int NodeBinding::nodeDestroy(lua_State* L) {
    Node& node = checkNode(L, 1);
    const CallScope scope(L);
    node.destroy();
    return 0;
}

// Listens with `on('destroyed', function, {owner = owner})`, called with every node of the tree right before it goes, descendants before their parents. A listener ends with its owner, and without one it takes the default owner.
int NodeBinding::treeOn(lua_State* L) {
    NodeTree& tree = checkTree(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    if (!haylen::core::EnumNames<TreeEvent>::fromName(name)) {
        throw std::runtime_error(std::format("The node tree has no event \"{}\". Its only event is \"destroyed\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = tree.destroyed.connect([function = listener.function, main](const Node& gone) {
        callListener(*function, main, gone);
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Listens with `on(event, function, {owner = owner})`, called with the node, or with the child for `childAdded` and `childRemoved`. A listener ends with its owner, and without one it takes the default owner.
int NodeBinding::nodeOn(lua_State* L) {
    const Node& node = checkNode(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<haylen::nodes::NodeEvent> event = haylen::core::EnumNames<haylen::nodes::NodeEvent>::fromName(name);
    if (!event) {
        throw std::runtime_error(std::format("The node has no event \"{}\". Its events are \"destroyed\", \"parentChanged\", \"childAdded\", \"childRemoved\" and \"enabledChanged\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = node.on(*event, [function = listener.function, main](const Node& subject) {
        callListener(*function, main, subject);
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

} // namespace haylen::lua::nodes
