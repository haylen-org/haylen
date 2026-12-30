#include "ui/UiBinding.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EventsBinding.hpp"
#include "core/ScriptedScene.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/GuiAnchorConverter.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/MissingMember.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/KindEvent.hpp"
#include "haylen/ui/MountLink.hpp"
#include "haylen/ui/PopupPlacement.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/native/NativeView.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "runtime/Owners.hpp"
#include "toolkit/StackScope.hpp"
#include "ui/CollectionBinding.hpp"
#include "ui/ComponentKindBinding.hpp"
#include "ui/DrawnElementsBinding.hpp"
#include "ui/FilePreviewBinding.hpp"
#include "ui/InspectorBinding.hpp"
#include "ui/LanguageProviderBinding.hpp"
#include "ui/ModelBinding.hpp"
#include "ui/NavigationBinding.hpp"
#include "ui/NodeBinding.hpp"
#include "ui/PropertyEditorBinding.hpp"
#include "ui/SurfaceBinding.hpp"
#include "ui/TransformBinding.hpp"

namespace haylen::lua {

template <> struct Type<haylen::ui::Gui> {
    static constexpr const char* kName = "haylen.Gui";
    using Storage = std::shared_ptr<haylen::ui::Gui>;
};

} // namespace haylen::lua

namespace haylen::lua::ui {

haylen::ui::Ui& UiBinding::getUi(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::ui::Ui>();
}

void UiBinding::pushRoot(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, kHandlersKey);
}

// A handler is a function stored under a key such as `onClick`, and it answers the event named `click`.
std::optional<std::string> UiBinding::handlerEvent(lua_State* L, int key, int value) {
    if (lua_type(L, key) != LUA_TSTRING || !lua_isfunction(L, value)) {
        return std::nullopt;
    }

    const std::string_view name = lua::Stack::read<std::string_view>(L, key);
    if (name.size() < 3 || !name.starts_with("on") || std::isupper(static_cast<unsigned char>(name[2])) == 0) {
        return std::nullopt;
    }

    std::string event(name.substr(2));
    event[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(event[0])));
    return event;
}

// Stores the function at the value index as `handlers[id][event]` in the handlers table at the given index.
void UiBinding::storeHandler(lua_State* L, int handlers, const std::string& id, const std::string& event, int value) {
    if (lua_getfield(L, handlers, id.c_str()) != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, handlers, id.c_str());
    }

    lua_pushvalue(L, value);
    lua_setfield(L, -2, event.c_str());
    lua_pop(L, 1);
}

// Stores every function of the table at the collected index, keyed by its event, as a handler of the node with the id.
void UiBinding::storeHandlers(lua_State* L, int handlers, const std::string& id, int collected) {
    lua_pushnil(L);
    while (lua_next(L, collected) != 0) {
        storeHandler(L, handlers, id, lua::Stack::read<std::string>(L, -2), lua_gettop(L));
        lua_pop(L, 1);
    }
}

void UiBinding::requireEvents(lua_State* L, int collected, std::string_view kind, const haylen::core::Json& types) {
    const std::vector<const haylen::ui::KindDescriptor*> kinds = getUi(L).getComponents().findReporting(kind, types);
    if (kinds.empty()) {
        return;
    }

    lua_pushnil(L);
    while (lua_next(L, collected) != 0) {
        lua_pop(L, 1);
        const std::string event = lua::Stack::read<std::string>(L, -1);
        if (std::ranges::any_of(kinds, [&event](const haylen::ui::KindDescriptor* reporting) { return reporting->hasEvent(event); })) {
            continue;
        }

        const std::string handler = toHandler(event);
        haylen::core::SimilarName similar(handler);
        for (const haylen::ui::KindDescriptor* reporting : kinds) {
            for (const haylen::ui::KindDescriptor* level = reporting; level != nullptr; level = level->getBase()) {
                std::ranges::for_each(level->getEventNames(), [&similar](std::string_view known) { similar.offer(toHandler(known)); });
            }
        }

        throw std::invalid_argument(std::format("The handler \"{}\" of {} answers no event of the kind.{}", handler, haylen::ui::PropertyReader::describeKind(kind), similar.getQuestion()));
    }
}

// The key of the handler of an event, such as `onClick` for `click`.
std::string UiBinding::toHandler(std::string_view event) {
    std::string handler = "on" + std::string(event);
    handler[2] = static_cast<char>(std::toupper(static_cast<unsigned char>(handler[2])));
    return handler;
}

std::string UiBinding::nextGeneratedId(lua_State* L) {
    pushRoot(L);
    lua_getfield(L, -1, "generated");
    const lua_Integer next = lua_tointeger(L, -1) + 1;
    lua_pop(L, 1);
    lua_pushinteger(L, next);
    lua_setfield(L, -2, "generated");
    lua_pop(L, 1);
    return "#" + std::to_string(next);
}

// Converts a node table into the JSON the GUI reads, pulling its handlers into the handlers table. Children come from a `children` list or from the array part of the node, which lets trees read like `ui.column{ui.label{...}}`. The limits of a GUI apply while converting, so a table that holds itself or shares its children many times over raises an error instead of growing without end.
haylen::core::Json UiBinding::convertNode(lua_State* L, int index, int handlers, std::size_t depth, std::size_t& count) {
    luaL_checktype(L, index, LUA_TTABLE);
    if (depth >= haylen::ui::Gui::kMaxDepth || ++count > haylen::ui::Gui::kMaxNodes) {
        throw std::runtime_error(std::format("A GUI is limited to {} levels and {} nodes.", haylen::ui::Gui::kMaxDepth, haylen::ui::Gui::kMaxNodes));
    }

    luaL_checkstack(L, LUA_MINSTACK, "the UI tree is nested too deeply");
    const int node = lua_absindex(L, index);
    const int base = lua_gettop(L);
    haylen::core::Json json = haylen::core::Json::object();
    lua_getfield(L, node, "kind");
    const std::string kind = lua_type(L, -1) == LUA_TSTRING ? lua::Stack::read<std::string>(L, -1) : std::string();
    lua_pop(L, 1);

    lua_newtable(L);
    const int collected = lua_gettop(L);
    bool hasHandlers = false;
    lua_pushnil(L);
    while (lua_next(L, node) != 0) {
        const int key = lua_gettop(L) - 1;
        const int value = lua_gettop(L);
        if (lua_type(L, key) == LUA_TNUMBER) {
            lua_pop(L, 1);
            continue;
        }

        if (lua_type(L, key) != LUA_TSTRING) {
            throw std::runtime_error("UI node keys must be strings.");
        }

        if (const std::optional<std::string> event = handlerEvent(L, key, value)) {
            if (handlers == 0) {
                throw std::runtime_error("A collection template takes no handlers. Handle the events of its parts on the collection, where they arrive with \"part\" and \"cell\".");
            }

            lua_pushvalue(L, value);
            lua_setfield(L, collected, event->c_str());
            hasHandlers = true;
        } else if (const std::string name = lua::Stack::read<std::string>(L, key); name != "children") {
            json[name] = name == "types" && isCollection(L, kind) ? convertTypes(L, value, depth, count) : convertValue(L, value, name, kind);
        }

        lua_pop(L, 1);
    }

    if (json.contains("id") && json["id"].is_string() && json["id"].get<std::string>().starts_with('#')) {
        throw std::runtime_error("UI ids starting with \"#\" are reserved for nodes the engine names.");
    }

    if (hasHandlers) {
        requireEvents(L, collected, kind, json.value("types", haylen::core::Json()));
        if (!json.contains("id")) {
            json["id"] = nextGeneratedId(L);
        }

        if (!json["id"].is_string()) {
            throw std::runtime_error("A UI node with handlers needs a string id.");
        }

        storeHandlers(L, handlers, json["id"].get<std::string>(), collected);
    }

    lua_settop(L, base);

    const std::vector<lua_Integer> inArray = listChildren(L, node);
    const bool listed = lua_getfield(L, node, "children") != LUA_TNIL;
    if (listed && !inArray.empty()) {
        throw std::runtime_error("A UI node takes children either in its \"children\" list or in its array part, not both.");
    }

    if (listed || !inArray.empty()) {
        const int children = listed ? lua_gettop(L) : node;
        luaL_checktype(L, children, LUA_TTABLE);
        haylen::core::Json list = haylen::core::Json::array();
        for (const lua_Integer child : listed ? listChildren(L, children) : inArray) {
            lua_rawgeti(L, children, child);
            list.push_back(convertNode(L, -1, handlers, depth + 1, count));
            lua_pop(L, 1);
        }

        json["children"] = std::move(list);
    }

    lua_settop(L, base);
    return json;
}

std::vector<lua_Integer> UiBinding::listChildren(lua_State* L, int index) {
    const int list = lua_absindex(L, index);
    std::vector<lua_Integer> places;
    lua_pushnil(L);
    while (lua_next(L, list) != 0) {
        if (lua_isinteger(L, -2) != 0 && lua_tointeger(L, -2) > 0 && !(lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0)) {
            places.push_back(lua_tointeger(L, -2));
        }

        lua_pop(L, 1);
    }

    std::ranges::sort(places);
    return places;
}

haylen::core::Json UiBinding::convertValue(lua_State* L, int index, std::string_view name, std::string_view kind) {
    try {
        return lua::JsonConverter::read(L, index);
    } catch (const std::invalid_argument& failure) {
        const std::string property = std::format("The property \"{}\" of {}", name, haylen::ui::PropertyReader::describeKind(kind.empty() ? "node" : kind));
        if (lua_isfunction(L, index)) {
            throw std::invalid_argument(property + " takes no function. A handler of an event starts with \"on\" and an upper-case letter, such as \"onClick\".");
        }

        if (!lua_isuserdata(L, index)) {
            throw std::invalid_argument(property + " is invalid: " + failure.what());
        }

        const bool named = luaL_getmetafield(L, index, "__name") == LUA_TSTRING;
        throw std::invalid_argument(std::format("{} takes a boolean, a number, a string or a table of them, not a {}.", property, named ? lua_tostring(L, -1) : luaL_typename(L, index)));
    }
}

haylen::core::Json UiBinding::convertTemplate(lua_State* L, int index) {
    std::size_t count = 0;
    return convertNode(L, index, 0, 0, count);
}

haylen::core::Json UiBinding::convertComponentTree(lua_State* L, int index, std::string_view kind) {
    const int node = lua_absindex(L, index);
    lua_newtable(L);
    const int handlers = lua_gettop(L);
    std::size_t count = 0;
    haylen::core::Json tree = convertNode(L, node, handlers, 0, count);

    lua_pushnil(L);
    if (lua_next(L, handlers) != 0) {
        throw std::invalid_argument(std::format("The tree that the component kind \"{}\" builds takes no handlers, since its nodes are built again whenever a property changes. Listen to the events of its nodes with \"ui.on\".", kind));
    }

    lua_settop(L, handlers - 1);
    return tree;
}

bool UiBinding::isCollection(lua_State* L, std::string_view kind) {
    const haylen::ui::KindDescriptor* found = getUi(L).getComponents().findKind(kind);
    return found != nullptr && found->isBuiltIn() && found->getName() == "collection";
}

// Converts the types of a collection, whose templates are node tables without handlers. Values of any other shape go to the collection as they are, which reports what is wrong with them.
haylen::core::Json UiBinding::convertTypes(lua_State* L, int index, std::size_t depth, std::size_t& count) {
    if (lua_type(L, index) != LUA_TTABLE) {
        return lua::JsonConverter::read(L, index);
    }

    const int types = lua_absindex(L, index);
    haylen::core::Json json = haylen::core::Json::object();
    lua_pushnil(L);
    while (lua_next(L, types) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error(std::format("The types of a collection are named by strings, not by a {}.", luaL_typename(L, -2)));
        }

        const std::string name = lua::Stack::read<std::string>(L, -2);
        if (lua_type(L, -1) != LUA_TTABLE) {
            json[name] = lua::JsonConverter::read(L, -1);
            lua_pop(L, 1);
            continue;
        }

        const int definition = lua_gettop(L);
        haylen::core::Json converted = haylen::core::Json::object();
        lua_pushnil(L);
        while (lua_next(L, definition) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING) {
                throw std::runtime_error(std::format("The fields of the collection type \"{}\" are named by strings, not by a {}.", name, luaL_typename(L, -2)));
            }

            const std::string key = lua::Stack::read<std::string>(L, -2);
            converted[key] = key == "template" && lua_istable(L, -1) ? convertNode(L, -1, 0, depth + 1, count) : lua::JsonConverter::read(L, -1);
            lua_pop(L, 1);
        }

        json[name] = std::move(converted);
        lua_pop(L, 1);
    }

    return json;
}

// Converts a properties table for `set`, collecting its handlers by event name into the table at the collected index. Every other key must be a property, and the types of a collection convert their templates.
haylen::core::Json UiBinding::convertProperties(lua_State* L, int index, int collected, std::string_view kind) {
    luaL_checktype(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    haylen::core::Json json = haylen::core::Json::object();
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        const int key = lua_gettop(L) - 1;
        const int value = lua_gettop(L);
        if (const std::optional<std::string> event = handlerEvent(L, key, value)) {
            lua_pushvalue(L, value);
            lua_setfield(L, collected, event->c_str());
        } else {
            luaL_argcheck(L, lua_type(L, key) == LUA_TSTRING, index, "property names must be strings");
            const std::string name = lua::Stack::read<std::string>(L, key);
            std::size_t count = 0;
            json[name] = name == "types" && isCollection(L, kind) ? convertTypes(L, value, 1, count) : convertValue(L, value, name, kind);
        }

        lua_pop(L, 1);
    }

    return json;
}

void UiBinding::collectIds(const haylen::core::Json& node, std::vector<std::string>& ids) {
    if (const auto id = node.find("id"); id != node.end() && id->is_string()) {
        ids.push_back(id->get<std::string>());
    }

    if (const auto children = node.find("children"); children != node.end()) {
        for (const haylen::core::Json& child : *children) {
            collectIds(child, ids);
        }
    }
}

// Pushes the handlers table of a mounted GUI, or nothing and `false` when it is not mounted.
bool UiBinding::pushHandlers(lua_State* L, const haylen::ui::Gui& gui) {
    pushRoot(L);
    lua_rawgetp(L, -1, &gui);
    lua_remove(L, -2);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        return false;
    }

    lua_getfield(L, -1, "handlers");
    lua_remove(L, -2);
    return true;
}

// Removes the handlers of the ids that left the GUI with a change of its nodes, and those of the nodes that were still disappearing at the change before, which the table `disappearing` of the GUI names.
void UiBinding::pruneHandlers(lua_State* L, int handlers, const haylen::ui::Gui& gui, std::vector<std::string> left) {
    const lua::StackScope scope(L);
    pushRoot(L);
    lua_rawgetp(L, -1, &gui);
    if (!lua_istable(L, -1)) {
        return;
    }

    const int entry = lua_gettop(L);
    if (lua_getfield(L, entry, "disappearing") == LUA_TTABLE) {
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            lua_pop(L, 1);
            if (std::string id = lua::Stack::read<std::string>(L, -1); gui.find(id) == nullptr) {
                left.push_back(std::move(id));
            }
        }
    }

    // The ids that disappear are gathered once, so a page that leaves whole costs what it holds.
    const std::set<std::string_view> going = gui.getDisappearing();
    lua_newtable(L);
    const int disappearing = lua_gettop(L);
    for (const std::string& id : left) {
        keepLastHandler(L, handlers, id, going.contains(id), disappearing);
    }

    lua_setfield(L, entry, "disappearing");
}

// The table of a node that disappears keeps its handler of `transitionEnd`, which hears the end of the motion after the node left, and every other node that left loses its handlers.
void UiBinding::keepLastHandler(lua_State* L, int handlers, const std::string& id, bool disappears, int disappearing) {
    if (lua_getfield(L, handlers, id.c_str()) != LUA_TTABLE) {
        lua_pop(L, 1);
        return;
    }

    if (!disappears) {
        lua_pop(L, 1);
        lua_pushnil(L);
        lua_setfield(L, handlers, id.c_str());
        return;
    }

    lua_pushboolean(L, 1);
    lua_setfield(L, disappearing, id.c_str());
    constexpr const char* kLast = haylen::ui::Component::TransitionEnded::kName.data();
    lua_createtable(L, 0, 1);
    lua_getfield(L, -2, kLast);
    lua_setfield(L, -2, kLast);
    lua_setfield(L, handlers, id.c_str());
    lua_pop(L, 1);
}

// Makes the nodes of a table of handler tables by node id report the events every kind reports that their handlers answer, such as `press`.
void UiBinding::listenToHandlers(lua_State* L, haylen::ui::Gui& gui, int handlers) {
    lua_pushnil(L);
    while (lua_next(L, handlers) != 0) {
        listenToEvents(L, gui, lua::Stack::read<std::string_view>(L, -2), lua_gettop(L));
        lua_pop(L, 1);
    }
}

void UiBinding::listenToEvents(lua_State* L, haylen::ui::Gui& gui, std::string_view id, int events) {
    lua_pushnil(L);
    while (lua_next(L, events) != 0) {
        if (const std::optional<haylen::ui::Component::Notice> notice = haylen::core::EnumNames<haylen::ui::Component::Notice>::fromName(lua::Stack::read<std::string_view>(L, -2))) {
            gui.listen(id, *notice, true);
        }

        lua_pop(L, 1);
    }
}

// Pushes the table listeners and handlers receive: the registered fields of the event plus `id`, `name` and `gui`, which is `nil` for GUIs mounted from C++, and for an event of a node inside a collection cell the `part` and the `cell` it came from.
void UiBinding::pushEventTable(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event) {
    lua::VariantConverter::pushFields(L, event.getType(), event.getValue());
    if (const auto* told = event.as<haylen::ui::KindEvent>()) {
        // clang-format off
        told->forEachField([L](const std::string& name, const haylen::core::Variant& value) {
            lua::VariantConverter::push(L, value);
            lua_setfield(L, -2, name.c_str());
        });
        // clang-format on
    }

    lua::Stack::push(L, event.getId());
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, event.getName());
    lua_setfield(L, -2, "name");
    if (const haylen::ui::NodeEvent::Cell* cell = event.getCell()) {
        pushCell(L, *cell);
    }

    if (const auto* native = event.as<haylen::ui::NativeView::Event>()) {
        lua::VariantConverter::push(L, native->data);
        lua_setfield(L, -2, "data");
    }

    pushRoot(L);
    if (lua_rawgetp(L, -1, &gui) == LUA_TTABLE) {
        lua_getfield(L, -1, "gui");
    } else {
        lua_pushnil(L);
    }

    lua_setfield(L, -4, "gui");
    lua_pop(L, 2);
}

// Sets the `part` of the event table at the top of the stack and its `cell`, whose `index` is `nil` for a cell without an item.
void UiBinding::pushCell(lua_State* L, const haylen::ui::NodeEvent::Cell& cell) {
    lua::Stack::push(L, cell.part);
    lua_setfield(L, -2, "part");
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, cell.item);
    lua_setfield(L, -2, "item");
    if (cell.index) {
        lua_pushinteger(L, static_cast<lua_Integer>(*cell.index));
        lua_setfield(L, -2, "index");
    }

    lua::Stack::push(L, cell.type);
    lua_setfield(L, -2, "type");
    lua_setfield(L, -2, "cell");
}

haylen::ui::Gui& UiBinding::checkGui(lua_State* L) {
    haylen::ui::Gui& gui = lua::Userdata::check<haylen::ui::Gui>(L, 1);
    gui.checkLiving();
    return gui;
}

// Mounts a tree with `mount(tree[, {placement = 'safe' or 'screen', layer = 0, owner = scene, sharedFocus = false, model = model, surface = surface}])` and returns the GUI. A GUI with an owner is unmounted when the owner is released, such as a scene when it unloads, and a GUI on a surface lays out and takes its input there.
int UiBinding::mount(lua_State* L) {
    haylen::ui::Placement placement = haylen::ui::Placement::Safe;
    int layer = 0;
    bool sharedFocus = false;
    std::shared_ptr<haylen::ui::Surface> surface;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kMountFields});
    if (fields) {
        const int kind = lua_getfield(L, 2, "placement");
        if (kind != LUA_TNIL) {
            const std::optional<haylen::ui::Placement> named = kind == LUA_TSTRING ? haylen::core::EnumNames<haylen::ui::Placement>::fromName(lua::Stack::read<std::string_view>(L, -1)) : std::nullopt;
            if (!named || *named == haylen::ui::Placement::Region) {
                throw std::runtime_error("The \"placement\" option must be \"safe\" or \"screen\". A screen of a navigation stack lays out in the area of its stack.");
            }

            placement = *named;
        }

        lua_pop(L, 1);
        fields->read("layer", layer);
        fields->read("sharedFocus", sharedFocus);
        if (fields->push("surface")) {
            surface = SurfaceBinding::toSurface(L, -1);
            lua_pop(L, 1);
        }
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    std::shared_ptr<haylen::ui::Gui> created = buildGui(L, 1, placement, sharedFocus);
    const int userdata = lua_gettop(L);
    if (fields && fields->push("model")) {
        bindModel(L, created, -1);
        lua_pop(L, 1);
    }

    // A GUI owned by a scene of the stack belongs to that scene, so it shows and leaves with it, while a GUI on a surface draws whenever its surface draws.
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    const std::shared_ptr<const haylen::core::Scene> scene = !surface && owner != 0 ? lua::core::ScriptedScene::find(L, owner) : nullptr;
    getUi(L).mount(created, {.layer = layer, .scene = scene, .surface = surface.get(), .owner = lifetime});

    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::MountLink>(getUi(L), created));
    }

    lua_pushvalue(L, userdata);
    lua::Owners::hold(L, owner);
    return 1;
}

// The GUI is registered before it mounts, so listeners of the mount event already receive its userdata.
std::shared_ptr<haylen::ui::Gui> UiBinding::buildGui(lua_State* L, int tree, haylen::ui::Placement placement, bool sharedFocus) {
    const int node = lua_absindex(L, tree);
    lua_newtable(L);
    const int handlers = lua_gettop(L);
    std::size_t count = 0;
    const haylen::core::Json converted = convertNode(L, node, handlers, 0, count);
    std::shared_ptr<haylen::ui::Gui> created = getUi(L).createGui(converted, placement);
    created->setSharedFocus(sharedFocus);
    listenToHandlers(L, *created, handlers);

    lua::Userdata::emplace<haylen::ui::Gui>(L, created);
    const int userdata = lua_gettop(L);
    pushRoot(L);
    lua_createtable(L, 0, 2);
    lua_pushvalue(L, userdata);
    lua_setfield(L, -2, "gui");
    lua_pushvalue(L, handlers);
    lua_setfield(L, -2, "handlers");
    lua_rawsetp(L, -2, created.get());
    lua_pop(L, 1);
    lua_remove(L, handlers);
    return created;
}

void UiBinding::pushGui(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui) {
    pushRoot(L);
    if (lua_rawgetp(L, -1, gui.get()) == LUA_TTABLE) {
        lua_getfield(L, -1, "gui");
    } else {
        lua_pushnil(L);
    }

    lua_replace(L, -3);
    lua_pop(L, 1);
}

std::shared_ptr<haylen::ui::Gui> UiBinding::toGui(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::ui::Gui>(L, index) == nullptr) {
        return nullptr;
    }

    return lua::Userdata::checkShared<haylen::ui::Gui>(L, index);
}

template <typename Mount> void UiBinding::pushGuiEvent(lua_State* L, const Mount& event) {
    lua_createtable(L, 0, 1);
    pushGui(L, event.gui);
    lua_setfield(L, -2, "gui");
}

// Handlers change only after the GUI accepted the properties, so a failed set leaves them as they were.
int UiBinding::guiSet(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    const std::string id = lua::Stack::read<std::string>(L, 2);

    if (!pushHandlers(L, self)) {
        throw std::runtime_error("The GUI is not mounted.");
    }

    const int handlers = lua_gettop(L);
    lua_newtable(L);
    const int collected = lua_gettop(L);
    const haylen::ui::Component* node = self.find(id);
    const std::string kind(node != nullptr ? node->getKind() : std::string_view());
    const haylen::core::Json properties = convertProperties(L, 3, collected, kind);
    if (node != nullptr) {
        requireEvents(L, collected, kind, properties.contains("types") ? properties.at("types") : self.getProperties(id).value_or(haylen::core::Json::object()).value("types", haylen::core::Json()));
    }

    self.set(id, properties);

    storeHandlers(L, handlers, id, collected);
    listenToEvents(L, self, id, collected);
    return 0;
}

// The style reads as the property `style` of the node does, and nil gives the node back the look of its theme, its variant and its classes.
int UiBinding::guiSetStyle(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    const std::string id = lua::Stack::read<std::string>(L, 2);
    if (lua_isnoneornil(L, 3)) {
        self.setStyle(id, haylen::ui::ComponentStyle{});
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    self.setStyle(id, lua::JsonConverter::read(L, 3));
    return 0;
}

// Handlers change only after the GUI accepted the new children. Then nodes that left the GUI or were built anew lose their old handlers and the new nodes get theirs.
int UiBinding::guiReplaceChildren(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    const std::string id = lua::Stack::read<std::string>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    if (!pushHandlers(L, self)) {
        throw std::runtime_error("The GUI is not mounted.");
    }

    const int handlers = lua_gettop(L);
    lua_newtable(L);
    const int collected = lua_gettop(L);

    haylen::core::Json children = haylen::core::Json::array();
    std::size_t count = 0;
    for (const lua_Integer child : listChildren(L, 3)) {
        lua_rawgeti(L, 3, child);
        children.push_back(convertNode(L, -1, collected, 1, count));
        lua_pop(L, 1);
    }

    std::vector<std::string> left = self.replaceChildren(id, children);
    CollectionBinding::prune(L, self);

    std::vector<std::string> rebuilt;
    for (const haylen::core::Json& child : children) {
        collectIds(child, rebuilt);
    }

    for (const std::string& node : rebuilt) {
        lua_pushnil(L);
        lua_setfield(L, handlers, node.c_str());
    }

    pruneHandlers(L, handlers, self, std::move(left));
    lua_pushnil(L);
    while (lua_next(L, collected) != 0) {
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_settable(L, handlers);
    }

    listenToHandlers(L, self, collected);
    return 0;
}

// Removes the handler of one event with `removeHandler(id, event)` and returns whether the node had one.
int UiBinding::guiRemoveHandler(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    const std::string id = lua::Stack::read<std::string>(L, 2);
    const std::string event = lua::Stack::read<std::string>(L, 3);

    if (!pushHandlers(L, self)) {
        throw std::runtime_error("The GUI is not mounted.");
    }

    const haylen::ui::Component* node = self.find(id);
    if (node == nullptr) {
        throw std::runtime_error(std::format("The GUI has no node with the id \"{}\".", id));
    }

    lua_createtable(L, 0, 1);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, event.c_str());
    requireEvents(L, lua_gettop(L), node->getKind(), self.getProperties(id).value_or(haylen::core::Json::object()).value("types", haylen::core::Json()));
    lua_pop(L, 1);
    if (lua_getfield(L, -1, id.c_str()) != LUA_TTABLE) {
        lua::Stack::push(L, false);
        return 1;
    }

    const bool found = lua_getfield(L, -1, event.c_str()) == LUA_TFUNCTION;
    lua_pop(L, 1);
    lua_pushnil(L);
    lua_setfield(L, -2, event.c_str());

    if (const std::optional<haylen::ui::Component::Notice> notice = haylen::core::EnumNames<haylen::ui::Component::Notice>::fromName(event)) {
        self.listen(id, *notice, false);
    }

    lua::Stack::push(L, found);
    return 1;
}

int UiBinding::guiGet(lua_State* L) {
    const std::optional<haylen::core::Json> properties = checkGui(L).getProperties(lua::Stack::read<std::string_view>(L, 2));
    if (!properties) {
        lua_pushnil(L);
        return 1;
    }

    lua::JsonConverter::push(L, *properties);
    return 1;
}

// Returns the size that the root measures at a width with `measure(width)`, both in design units or the UI units of its surface, such as the height that a card of text needs in a column of that width.
int UiBinding::guiMeasure(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    const auto width = lua::Stack::read<float>(L, 2);
    if (!std::isfinite(width) || width <= 0.0F) {
        throw std::runtime_error("A GUI measures at a width that is a positive number.");
    }

    haylen::ui::Context& context = getUi(L).getContext(self);
    const float scale = context.getBackend().getScale();
    const haylen::math::Vec2 size = self.measure(context, width / scale);
    lua::Stack::push(L, size * scale);
    return 1;
}

// Returns where a node was last drawn with `bounds(id)`, in the design coordinates of screen canvases or the UI units of its surface, where `surface:pointer` takes its places, or `nil` before it was drawn.
int UiBinding::guiBounds(lua_State* L) {
    const haylen::ui::Gui& self = checkGui(L);
    const haylen::ui::Component* component = self.find(lua::Stack::read<std::string_view>(L, 2));
    if (component == nullptr || component->getBounds().isEmpty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, getUi(L).getContext(self).toDesign(component->getBounds()));
    return 1;
}

// Returns the topmost node at a point in design units, or in the UI units of the surface of the GUI, that takes the pointer as the GUI drew it in its last frame, as `{id = "save", kind = "button"}`, or `nil` where every node lets the point through.
int UiBinding::guiHitTest(lua_State* L) {
    const haylen::ui::Gui& self = checkGui(L);
    const haylen::math::Vec2 point{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    const haylen::ui::Component* node = self.hitTest(getUi(L).getContext(self).toUi(point));
    if (node == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, std::string_view(node->getId()));
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, node->getKind());
    lua_setfield(L, -2, "kind");
    return 1;
}

// The states of a node as it last drew, as a set of their names, such as `{hovered = true, focused = true}`.
int UiBinding::guiStates(lua_State* L) {
    const std::string_view id = lua::Stack::read<std::string_view>(L, 2);
    const haylen::ui::Component* component = checkGui(L).find(id);
    if (component == nullptr) {
        throw std::invalid_argument("The GUI has no node with the id \"" + std::string(id) + "\".");
    }

    const haylen::ui::InteractionState& interaction = component->getInteraction();
    lua_createtable(L, 0, 2);
    for (const auto& [name, state] : haylen::core::EnumNames<haylen::ui::InteractionState::State>::kNames) {
        if (interaction.has(state)) {
            lua::Stack::push(L, true);
            lua_setfield(L, -2, std::string(name).c_str());
        }
    }

    return 1;
}

int UiBinding::guiHas(lua_State* L) {
    lua::Stack::push(L, checkGui(L).find(lua::Stack::read<std::string_view>(L, 2)) != nullptr);
    return 1;
}

int UiBinding::guiCommand(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    const auto id = lua::Stack::read<std::string_view>(L, 2);
    const auto name = lua::Stack::read<std::string_view>(L, 3);
    const haylen::core::Json arguments = lua_isnoneornil(L, 4) ? haylen::core::Json::object() : lua::JsonConverter::read(L, 4);
    self.command(getUi(L).getContext(self), id, name, arguments);
    return 0;
}

int UiBinding::guiClose(lua_State* L) {
    lua::Stack::push(L, getUi(L).unmount(checkGui(L)));
    return 1;
}

int UiBinding::guiVisible(lua_State* L) {
    lua::Stack::push(L, checkGui(L).isVisible());
    return 1;
}

int UiBinding::guiSetVisible(lua_State* L) {
    checkGui(L).setVisible(lua::Stack::read<bool>(L, 3));
    return 0;
}

int UiBinding::guiSharedFocus(lua_State* L) {
    lua::Stack::push(L, checkGui(L).hasSharedFocus());
    return 1;
}

int UiBinding::guiSetSharedFocus(lua_State* L) {
    checkGui(L).setSharedFocus(lua::Stack::read<bool>(L, 3));
    return 0;
}

int UiBinding::guiModel(lua_State* L) {
    const haylen::ui::Gui& gui = checkGui(L);
    pushRoot(L);
    if (lua_rawgetp(L, -1, &gui) != LUA_TTABLE) {
        lua_pushnil(L);
        return 1;
    }

    lua_getfield(L, -1, "model");
    return 1;
}

int UiBinding::guiSetModel(lua_State* L) {
    bindModel(L, lua::Userdata::checkShared<haylen::ui::Gui>(L, 1), 3);
    return 0;
}

void UiBinding::bindModel(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui, int model) {
    const int value = lua_absindex(L, model);
    if (!lua_isnil(L, value) && lua::Userdata::test<haylen::ui::Model>(L, value) == nullptr) {
        throw std::invalid_argument("The model of a GUI is a model that \"ui.newModel\" makes, or nil to let the GUI go of its model.");
    }

    gui->setModel(lua_isnil(L, value) ? nullptr : lua::Userdata::checkShared<haylen::ui::Model>(L, value));

    const lua::StackScope scope(L);
    pushRoot(L);
    if (lua_rawgetp(L, -1, gui.get()) == LUA_TTABLE) {
        lua_pushvalue(L, value);
        lua_setfield(L, -2, "model");
    }
}

int UiBinding::guiMounted(lua_State* L) {
    lua::Stack::push(L, getUi(L).isMounted(checkGui(L)));
    return 1;
}

// Returns the transform handle of the node with the id, whose offset, scale, opacity and tint tweens animate without running Lua.
int UiBinding::guiTransform(lua_State* L) {
    const std::string id = lua::Stack::read<std::string>(L, 2);
    haylen::ui::Component* component = checkGui(L).find(id);
    if (component == nullptr) {
        throw std::runtime_error(std::format("The GUI has no node with the id \"{}\".", id));
    }

    // The GUI keeps one handle per node, so a tween, which holds its target weakly, runs for as long as the GUI does.
    const std::string key = "transform " + id;
    lua::Userdata::pushField(L, 1, key.c_str());

    if (lua::Userdata::test<haylen::ui::Transform>(L, -1) == component->getTransform().get()) {
        return 1;
    }

    lua_pop(L, 1);
    TransformBinding::push(L, component->getTransform());
    lua::Userdata::setField(L, 1, key.c_str(), -1);
    return 1;
}

// Returns the handle of the node with the id, whose properties Lua reads and writes by name, the same one while the node exists.
int UiBinding::guiNode(lua_State* L) {
    const std::shared_ptr<haylen::ui::Gui>& gui = lua::Userdata::checkShared<haylen::ui::Gui>(L, 1);
    const std::string id = lua::Stack::read<std::string>(L, 2);
    const haylen::ui::Component* component = gui->find(id);
    if (component == nullptr) {
        throw std::runtime_error(std::format("The GUI has no node with the id \"{}\".", id));
    }

    // The GUI keeps one handle per node, so a tween, which holds its target weakly, runs for as long as the GUI does.
    const std::string key = "node " + id;
    lua::Userdata::pushField(L, 1, key.c_str());
    const NodeBinding::Node* cached = lua::Userdata::test<NodeBinding::Node>(L, -1);
    if (cached != nullptr && cached->handle == component->getHandle()) {
        return 1;
    }

    lua_pop(L, 1);
    NodeBinding::push(L, gui, *component);
    lua::Userdata::setField(L, 1, key.c_str(), -1);
    return 1;
}

// Returns the handle of the collection with the id, the same one while the node exists.
int UiBinding::guiCollection(lua_State* L) {
    const std::shared_ptr<haylen::ui::Gui>& gui = lua::Userdata::checkShared<haylen::ui::Gui>(L, 1);
    if (!getUi(L).isMounted(*gui)) {
        throw std::runtime_error("The GUI is not mounted.");
    }

    CollectionBinding::push(L, gui, gui->getCollection(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int UiBinding::guiPlacement(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::Placement>::name(checkGui(L).getPlacement()));
    return 1;
}

// Anchors the GUI with `anchorTo(anchor)` to a value of a type that places GUIs, such as an anchor of `haylen.graphics3d`, or lays it out again in its placement with `anchorTo(nil)`. The GUI keeps the anchor, which `gui.anchor` returns.
int UiBinding::guiAnchorTo(lua_State* L) {
    haylen::ui::Gui& self = checkGui(L);
    lua_settop(L, 2);
    self.setAnchor(lua_isnil(L, 2) ? nullptr : lua::GuiAnchorConverter::check(L, 2));
    lua::Userdata::setField(L, 1, "anchor", 2);
    return 0;
}

int UiBinding::guiAnchor(lua_State* L) {
    static_cast<void>(checkGui(L));
    lua::Userdata::pushField(L, 1, "anchor");
    return 1;
}

// Builds a node table with `node(kind, properties)`, the long form of `ui.<kind>{...}`.
int UiBinding::node(lua_State* L) {
    const std::string kind = lua::Stack::read<std::string>(L, 1);
    if (!getUi(L).getComponents().contains(kind)) {
        throw std::runtime_error(std::format("There is no UI component kind named \"{}\".", kind));
    }

    if (lua_isnoneornil(L, 2)) {
        lua_newtable(L);
    } else {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_pushvalue(L, 2);
    }

    lua::Stack::push(L, kind);
    lua_setfield(L, -2, "kind");
    return 1;
}

int UiBinding::kindBuilder(lua_State* L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    return node(L);
}

// Makes `ui.button{...}` and every other registered kind a shortcut for `node(kind, ...)`.
int UiBinding::moduleIndex(lua_State* L) {
    const std::string_view key = lua::Stack::read<std::string_view>(L, 2);
    if (!getUi(L).getComponents().contains(key)) {
        haylen::core::SimilarName similar(key);
        for (const std::string& kindName : getUi(L).getComponents().getKinds()) {
            similar.offer(kindName);
        }

        lua::MissingMember::raise(L, "The module \"haylen.ui\" has no member", 2, {1}, std::move(similar));
    }

    lua_pushvalue(L, 2);
    lua_pushcclosure(L, &lua::Binding::native<&kindBuilder>, 1);
    return 1;
}

// Switches the theme with `setTheme(name[, {transition = ...}])`, at once or through a transition that names a duration of the theme such as `motion.medium`, a number of seconds, `none`, or a table with its `duration` and its `ease`, an easing of the theme such as `motion.emphasized` or the four numbers of a cubic Bézier.
int UiBinding::setTheme(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    haylen::ui::Ui& plugin = getUi(L);
    haylen::ui::Ui::ThemeTransition transition;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kSetThemeFields});
        lua_getfield(L, 2, "transition");
        transition = readTransition(L, lua_gettop(L), plugin.getTheme());
        lua_pop(L, 1);
    }

    plugin.setTheme(name, transition);
    return 0;
}

haylen::ui::Ui::ThemeTransition UiBinding::readTransition(lua_State* L, int index, const haylen::ui::Theme& theme) {
    haylen::ui::Ui::ThemeTransition transition{.duration = 0.0F, .ease = theme.getEasing(haylen::ui::Theme::Easing::Standard)};
    if (lua_isnil(L, index)) {
        return transition;
    }

    if (lua_type(L, index) == LUA_TSTRING && lua::Stack::read<std::string_view>(L, index) == "none") {
        return transition;
    }

    if (lua_type(L, index) != LUA_TTABLE) {
        transition.duration = readThemeDuration(L, index, theme);
        return transition;
    }

    lua::Table::checkFields(L, index, {kTransitionFields});
    lua_getfield(L, index, "duration");
    transition.duration = lua_isnil(L, -1) ? theme.getDuration(haylen::ui::Theme::Duration::Medium) : readThemeDuration(L, lua_gettop(L), theme);
    lua_pop(L, 1);
    lua_getfield(L, index, "ease");
    if (!lua_isnil(L, -1)) {
        transition.ease = readThemeEasing(L, lua_gettop(L), theme);
    }

    lua_pop(L, 1);
    return transition;
}

float UiBinding::readThemeDuration(lua_State* L, int index, const haylen::ui::Theme& theme) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        const auto seconds = static_cast<float>(lua_tonumber(L, index));
        if (!(seconds >= 0.0F && seconds <= kMaximumTransition)) {
            throw std::runtime_error(std::format("The duration of a theme transition must be from 0 to {} seconds.", kMaximumTransition));
        }

        return seconds;
    }

    const std::string_view name = lua_type(L, index) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, index) : std::string_view();
    const std::optional<haylen::ui::Theme::Duration> token = name.starts_with(haylen::ui::Theme::kMotionPrefix) ? haylen::core::EnumNames<haylen::ui::Theme::Duration>::fromName(name.substr(haylen::ui::Theme::kMotionPrefix.size())) : std::nullopt;
    if (!token) {
        throw std::runtime_error("The duration of a theme transition must be a number of seconds or a duration of the theme: \"motion.short\", \"motion.medium\" or \"motion.long\".");
    }

    return theme.getDuration(*token);
}

haylen::ui::Theme::Bezier UiBinding::readThemeEasing(lua_State* L, int index, const haylen::ui::Theme& theme) {
    if (lua_type(L, index) == LUA_TTABLE && lua_rawlen(L, index) == 4) {
        std::array<float, 4> points{};
        for (std::size_t point = 0; point < points.size(); ++point) {
            lua_rawgeti(L, index, static_cast<lua_Integer>(point + 1));
            if (lua_type(L, -1) != LUA_TNUMBER) {
                throw std::runtime_error("The ease of a theme transition must be four numbers of a cubic Bezier, such as {0.2, 0, 0, 1}.");
            }

            points[point] = static_cast<float>(lua_tonumber(L, -1));
            lua_pop(L, 1);
        }

        if (points[0] < 0.0F || points[0] > 1.0F || points[2] < 0.0F || points[2] > 1.0F) {
            throw std::runtime_error("The ease of a theme transition must keep its first and third numbers from 0 to 1, since time moves only forward.");
        }

        return {.x1 = points[0], .y1 = points[1], .x2 = points[2], .y2 = points[3]};
    }

    const std::string_view name = lua_type(L, index) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, index) : std::string_view();
    const std::optional<haylen::ui::Theme::Easing> token = name.starts_with(haylen::ui::Theme::kMotionPrefix) ? haylen::core::EnumNames<haylen::ui::Theme::Easing>::fromName(name.substr(haylen::ui::Theme::kMotionPrefix.size())) : std::nullopt;
    if (!token) {
        throw std::runtime_error("The ease of a theme transition must be an easing of the theme, such as \"motion.standard\" or \"motion.emphasized\", or the four numbers of a cubic Bezier.");
    }

    return theme.getEasing(*token);
}

// Returns the value of a token of the theme on screen with `themeToken(name)`: a length of `space` or `radius` and a duration of `motion` as a number, an easing of `motion` as its four numbers, a spring of `motion` as a table, a step of `type` as a table of its font, size, weight and slant, a level of `elevation` as a table of its shadows and tint, and a color of `palette` as a color.
int UiBinding::themeToken(lua_State* L) {
    using Theme = haylen::ui::Theme;
    const std::string_view name = lua::Stack::read<std::string_view>(L, 1);
    const Theme& theme = getUi(L).getTheme();
    if (const std::optional<Theme::Length> length = Theme::LengthTokens::fromName(name)) {
        lua::Stack::push(L, theme.getLength(*length));
        return 1;
    }

    if (name.starts_with(Theme::kPalettePrefix)) {
        const haylen::math::Color* color = theme.findPaletteColor(name.substr(Theme::kPalettePrefix.size()));
        if (color == nullptr) {
            throw std::runtime_error(std::format("The palette of the theme has no color named \"{}\".", name));
        }

        lua::Stack::push(L, *color);
        return 1;
    }

    if (name.starts_with(Theme::kTypePrefix)) {
        if (const std::optional<Theme::TypeRole> step = haylen::core::EnumNames<haylen::ui::Theme::TypeRole>::fromName(name.substr(Theme::kTypePrefix.size()))) {
            pushTypeStyle(L, theme.getType(*step));
            return 1;
        }
    }

    if (name.starts_with(Theme::kMotionPrefix)) {
        const std::string_view token = name.substr(Theme::kMotionPrefix.size());
        if (const std::optional<Theme::Duration> duration = haylen::core::EnumNames<haylen::ui::Theme::Duration>::fromName(token)) {
            lua::Stack::push(L, theme.getDuration(*duration));
            return 1;
        }

        if (const std::optional<Theme::Easing> easing = haylen::core::EnumNames<haylen::ui::Theme::Easing>::fromName(token)) {
            const Theme::Bezier& curve = theme.getEasing(*easing);
            lua::Stack::push(L, std::vector<float>{curve.x1, curve.y1, curve.x2, curve.y2});
            return 1;
        }

        if (const std::optional<Theme::Spring> spring = haylen::core::EnumNames<haylen::ui::Theme::Spring>::fromName(token)) {
            const Theme::SpringValues& values = theme.getSpring(*spring);
            lua_createtable(L, 0, 3);
            setField(L, "stiffness", values.stiffness);
            setField(L, "damping", values.damping);
            setField(L, "mass", values.mass);
            return 1;
        }
    }

    if (name.starts_with(Theme::kElevationPrefix)) {
        int level = -1;
        const std::string_view digits = name.substr(Theme::kElevationPrefix.size());
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), level);
        if (error == std::errc{} && end == digits.data() + digits.size() && level >= 0 && level < static_cast<int>(Theme::kElevationCount)) {
            pushElevation(L, getUi(L).getContext().getElevation(static_cast<float>(level)));
            return 1;
        }
    }

    throw std::runtime_error(std::format("The theme has no token named \"{}\". A token is a space such as \"space.medium\", a radius such as \"radius.small\", a step of the type scale such as \"type.bodyLarge\", a level such as \"elevation.2\", a motion such as \"motion.medium\" or a color of the palette such as \"palette.ocean\".", name));
}

void UiBinding::pushTypeStyle(lua_State* L, const haylen::ui::Theme::TypeStyle& type) {
    lua_createtable(L, 0, 4);
    setField(L, "font", type.font);
    setField(L, "size", type.size);
    setField(L, "weight", type.weight);
    setField(L, "italic", type.italic);
}

void UiBinding::pushElevation(lua_State* L, const haylen::ui::Theme::Elevation& elevation) {
    lua_createtable(L, 0, 3);
    for (const auto& [field, cast] : {std::pair{"key", &elevation.key}, std::pair{"ambient", &elevation.ambient}}) {
        lua_createtable(L, 0, 6);
        setField(L, "x", cast->x);
        setField(L, "y", cast->y);
        setField(L, "blur", cast->blur);
        setField(L, "spread", cast->spread);
        setField(L, "opacity", cast->opacity);
        setField(L, "color", std::string(haylen::ui::Theme::colorName(cast->color)));
        lua_setfield(L, -2, field);
    }

    setField(L, "tint", elevation.tint);
}

int UiBinding::theme(lua_State* L) {
    lua::Stack::push(L, getUi(L).getThemeName());
    return 1;
}

int UiBinding::themes(lua_State* L) {
    lua::Stack::push(L, getUi(L).getThemes());
    return 1;
}

// Loads a theme file with `loadTheme(path, {base, owner})` and returns the `Connection` that takes it out.
int UiBinding::loadTheme(lua_State* L) {
    const auto path = lua::Stack::read<std::string_view>(L, 1);
    const std::optional<lua::Options> options = lua::Options::find(L, 2, {kThemeFields});
    const std::string base = readThemeBase(options);
    const lua::Owners::Listener owner = lua::Owners::readOwner(L, options);
    lua::Owners::pushConnection(L, owner, getUi(L).loadTheme(lua::Runtime::getEngine(L), path, base, owner.lifetime));
    return 1;
}

// Adds a theme from a table in the theme file format with `addTheme(definition, {base, owner})` and returns the `Connection` that takes it out.
int UiBinding::addTheme(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const haylen::core::Json definition = lua::JsonConverter::read(L, 1);
    const std::optional<lua::Options> options = lua::Options::find(L, 2, {kThemeFields});
    const std::string base = readThemeBase(options);
    const lua::Owners::Listener owner = lua::Owners::readOwner(L, options);
    lua::Owners::pushConnection(L, owner, getUi(L).addTheme(lua::Runtime::getEngine(L), haylen::core::JsonReader::fromTable(definition, "ui.addTheme"), base, owner.lifetime));
    return 1;
}

std::string UiBinding::readThemeBase(const std::optional<lua::Options>& options) {
    std::string base(haylen::ui::Ui::kDefaultTheme);
    if (options) {
        options->read("base", base);
    }

    return base;
}

int UiBinding::themeColor(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::optional<haylen::ui::Theme::Color> role = haylen::ui::Theme::colorFromName(name);
    if (!role) {
        throw std::runtime_error(std::format("The theme has no color role named \"{}\".", name));
    }

    lua::Stack::push(L, getUi(L).getTheme().getColor(*role));
    return 1;
}

int UiBinding::themeMetric(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::optional<haylen::ui::Theme::Metric> role = haylen::ui::Theme::metricFromName(name);
    if (!role) {
        throw std::runtime_error(std::format("The theme has no metric named \"{}\".", name));
    }

    haylen::ui::Ui& ui = getUi(L);
    lua::Stack::push(L, ui.getContext().growWithText(*role, ui.getTheme().getMetric(*role)));
    return 1;
}

int UiBinding::themeImageFilter(lua_State* L) {
    lua::Stack::push(L, std::string(haylen::core::EnumNames<haylen::graphics::Texture::Filter>::name(getUi(L).getImageFilter())));
    return 1;
}

// Names an image made at run time with `ui.addImage(name, source, {owner})`, from a texture, a render target, a vector image or an image, which turns into a texture with the image filter of the theme, and returns the `Connection` that takes it out.
int UiBinding::addImage(lua_State* L) {
    const auto name = lua::Stack::read<std::string_view>(L, 1);
    const lua::Owners::Listener owner = lua::Owners::readOwner(L, 3);
    haylen::ui::ImageLibrary& library = getUi(L).getImages();
    haylen::core::Connection connection;
    if (const auto* target = lua::Userdata::test<haylen::graphics::RenderTarget>(L, 2)) {
        connection = library.addTexture(name, target->getTexture(), owner.lifetime);
    } else if (const auto* vector = lua::Userdata::test<haylen::graphics::VectorImage>(L, 2)) {
        connection = library.addVector(name, *vector, owner.lifetime);
    } else if (const auto* image = lua::Userdata::test<haylen::graphics::Image>(L, 2)) {
        const haylen::graphics::Texture::Filter filter = getUi(L).getImageFilter();
        connection = library.addTexture(name, lua::Runtime::getEngine(L).getGraphics().createTexture(*image, {.filter = filter}), owner.lifetime);
    } else {
        connection = library.addTexture(name, lua::Userdata::check<haylen::graphics::Texture>(L, 2), owner.lifetime);
    }

    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

// Returns a font role of the active theme as `{font, size, lineHeight, bold, italic, ligatures}`, where a line is as tall as one the face of the role lays out at its size.
int UiBinding::themeFont(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::optional<haylen::ui::Theme::Font> role = haylen::core::EnumNames<haylen::ui::Theme::Font>::fromName(name);
    if (!role) {
        throw std::runtime_error(std::format("The theme has no font role named \"{}\".", name));
    }

    haylen::ui::Ui& plugin = getUi(L);
    const haylen::ui::Theme::FontStyle& style = plugin.getTheme().getFont(*role);
    const std::shared_ptr<haylen::text::FontFamily> family = plugin.getContext().getFontFamily(style.font);
    const haylen::text::Font& face = *family->select(style.bold, style.italic, false).font;

    lua_createtable(L, 0, 6);
    lua::Stack::push(L, style.font);
    lua_setfield(L, -2, "font");
    lua::Stack::push(L, style.size);
    lua_setfield(L, -2, "size");
    lua::Stack::push(L, face.getLineHeight(style.size));
    lua_setfield(L, -2, "lineHeight");
    lua::Stack::push(L, style.bold);
    lua_setfield(L, -2, "bold");
    lua::Stack::push(L, style.italic);
    lua_setfield(L, -2, "italic");
    lua::Stack::push(L, style.ligatures);
    lua_setfield(L, -2, "ligatures");
    return 1;
}

// Returns the image of a surface of the active theme as `{slice, scale, padding = {top, right, bottom, left}, tint, colorize}`, or `nil` for a surface painted with flat colors.
int UiBinding::themeSurface(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::optional<haylen::ui::Theme::Surface> role = haylen::core::EnumNames<haylen::ui::Theme::Surface>::fromName(name);
    if (!role) {
        throw std::runtime_error(std::format("The theme has no surface named \"{}\".", name));
    }

    const haylen::ui::Theme::Image* image = getUi(L).getTheme().getSurface(*role);
    if (image == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 6);
    if (image->vector.empty()) {
        lua::Stack::push(L, image->slice);
        lua_setfield(L, -2, "slice");
        lua::Stack::push(L, image->scale);
        lua_setfield(L, -2, "scale");
    } else if (const haylen::ui::Surfaces::Frame raster = haylen::ui::Surfaces::rasterSlice(getUi(L).getContext(), *image); raster.slice.isValid()) {
        lua::Stack::push(L, raster.slice);
        lua_setfield(L, -2, "slice");
        lua::Stack::push(L, raster.scale);
        lua_setfield(L, -2, "scale");
    }

    if (!image->vector.empty()) {
        lua::Stack::push(L, image->vector);
        lua_setfield(L, -2, "vector");
    }

    lua::Stack::push(L, std::vector<float>{image->padding.top, image->padding.right, image->padding.bottom, image->padding.left});
    lua_setfield(L, -2, "padding");
    lua::Stack::push(L, image->tint);
    lua_setfield(L, -2, "tint");
    lua::Stack::push(L, image->colorize);
    lua_setfield(L, -2, "colorize");
    return 1;
}

// Returns the sound the active theme gives an interaction as `{sound, bus, volume, interval}`, or `nil` for an interaction that plays nothing.
int UiBinding::themeSound(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::optional<haylen::ui::Theme::Sound> role = haylen::core::EnumNames<haylen::ui::Theme::Sound>::fromName(name);
    if (!role) {
        throw std::runtime_error(std::format("The theme has no sound named \"{}\".", name));
    }

    const haylen::ui::Theme::Cue* cue = getUi(L).getTheme().getSound(*role);
    if (cue == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, cue->sound);
    lua_setfield(L, -2, "sound");
    lua::Stack::push(L, cue->bus);
    lua_setfield(L, -2, "bus");
    lua::Stack::push(L, cue->volume);
    lua_setfield(L, -2, "volume");
    lua::Stack::push(L, cue->interval);
    lua_setfield(L, -2, "interval");
    return 1;
}

// Calls `listener(event)` for every event of every mounted GUI with `on('event', listener[, {owner = scene}])` and returns the connection. The listener ends when its owner is released, such as a scene when it unloads, and without the option it belongs to the default owner.
int UiBinding::on(lua_State* L) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 1);
    if (!haylen::core::EnumNames<ModuleEvent>::fromName(name)) {
        const std::string message = std::format("The module \"haylen.ui\" has no event \"{}\". Its only event is \"event\".", name);
        throw std::runtime_error(message);
    }

    luaL_checktype(L, 2, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 3, {kOwnerFields}));

    haylen::core::Signal<haylen::ui::Gui&, const haylen::ui::NodeEvent&>::Options options;
    if (owner != 0) {
        options.owner = lua::Owners::getLifetime(L, owner);
    }

    auto function = std::make_shared<lua::Owners::Function>(L, 2, owner);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = getUi(L).events.connect([function, main](haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event) {
        callListener(main, *function, gui, event);
    }, std::move(options));
    // clang-format on

    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

// A failure of the listener reaches the error screen instead of escaping into the signal that delivers the event.
void UiBinding::callListener(lua_State* L, const lua::Owners::Function& listener, haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event) {
    // clang-format off
    lua::Runtime::runReporting(L, [&] {
        const lua::StackScope scope(L);
        if (!listener.push(L)) {
            return;
        }

        pushEventTable(L, gui, event);
        lua::Runtime::protectedCall(L, 1, 0);
    });
    // clang-format on
}

int UiBinding::covering(lua_State* L) {
    const haylen::math::Vec2 point{lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)};
    lua::Stack::push(L, getUi(L).isCovering(point));
    return 1;
}

// Answers for the mouse of the app without an argument, and for the finger whose id it takes.
int UiBinding::usingPointer(lua_State* L) {
    const haylen::ui::Ui& plugin = getUi(L);
    const bool used = lua_isnoneornil(L, 1) ? plugin.isUsingPointer() : plugin.isUsingPointer(lua::Stack::read<std::uint64_t>(L, 1));
    lua::Stack::push(L, used);
    return 1;
}

// Returns how the gesture arenas of the last pointers on the GUIs ended, the oldest first, each as `{pointer, device, reason, time}` with the `gesture` that won and the `id` and `kind` of its node, which are absent when no gesture won.
int UiBinding::gestureDecisions(lua_State* L) {
    const std::span<const haylen::ui::GuiLayer::Decision> decisions = getUi(L).getGuiLayer().getDecisions();
    lua_createtable(L, static_cast<int>(decisions.size()), 0);
    lua_Integer index = 0;
    for (const haylen::ui::GuiLayer::Decision& decision : decisions) {
        lua_createtable(L, 0, 7);
        lua_pushinteger(L, static_cast<lua_Integer>(decision.arena.pointer));
        lua_setfield(L, -2, "pointer");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::PointerEvent::Device>::name(decision.arena.device));
        lua_setfield(L, -2, "device");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::GestureArena::Reason>::name(decision.arena.reason));
        lua_setfield(L, -2, "reason");
        lua::Stack::push(L, decision.time);
        lua_setfield(L, -2, "time");
        if (decision.arena.winner) {
            lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::GestureArena::Gesture>::name(decision.arena.gesture));
            lua_setfield(L, -2, "gesture");
        }

        const std::shared_ptr<haylen::ui::Gui> gui = decision.gui.lock();
        const haylen::ui::Component* node = gui ? gui->findNode(decision.node) : nullptr;
        if (node != nullptr) {
            lua::Stack::push(L, std::string_view(node->getId()));
            lua_setfield(L, -2, "id");
            lua::Stack::push(L, node->getKind());
            lua_setfield(L, -2, "kind");
        }

        lua_rawseti(L, -2, ++index);
    }

    return 1;
}

int UiBinding::usingWheel(lua_State* L) {
    lua::Stack::push(L, getUi(L).isUsingWheel());
    return 1;
}

int UiBinding::usingKeyboard(lua_State* L) {
    lua::Stack::push(L, getUi(L).isUsingKeyboard());
    return 1;
}

// Returns the table `{gui, id, item, part}` of what holds the focus with `focused()`, or `nil` when no mounted GUI holds it.
int UiBinding::focused(lua_State* L) {
    const haylen::ui::Ui& plugin = getUi(L);
    const haylen::ui::FocusNavigator& focus = plugin.getKeysFocus();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.findMounted(focus.getFocusedGui());
    if (!gui) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    pushGui(L, gui);
    lua_setfield(L, -2, "gui");
    for (const auto& [key, value] : {std::pair{"id", focus.getFocusedName()}, std::pair{"item", focus.getFocusedItem()}, std::pair{"part", focus.getFocusedPart()}}) {
        if (!value.empty()) {
            lua::Stack::push(L, value);
            lua_setfield(L, -2, key);
        }
    }

    return 1;
}

int UiBinding::focusOwner(lua_State* L) {
    lua::Stack::push(L, getUi(L).getFocusOwner());
    return 1;
}

int UiBinding::clearFocus(lua_State* L) {
    getUi(L).clearFocus();
    return 0;
}

int UiBinding::focusRingVisible(lua_State* L) {
    lua::Stack::push(L, getUi(L).getKeysFocus().isRingVisible());
    return 1;
}

// Returns the area that popups stay inside, in design units: the safe area above the on-screen keyboard, inside the margin of popups.
int UiBinding::popupArea(lua_State* L) {
    haylen::ui::Ui& plugin = getUi(L);
    lua::Stack::push(L, plugin.getContext().toDesign(plugin.getBackend().getPopupArea()));
    return 1;
}

// Places a popup of a size next to an anchor inside an area with `placePopup(anchor, size, area, {side, align, gap})`, and returns its `frame`, the `side` it took and where its `arrow` points along that side.
int UiBinding::placePopup(lua_State* L) {
    haylen::ui::PopupPlacement::Request request{
        .anchor = lua::Stack::read<haylen::math::Rect2D>(L, 1),
        .size = lua::Stack::read<haylen::math::Vec2>(L, 2),
        .area = lua::Stack::read<haylen::math::Rect2D>(L, 3),
    };

    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kPopupFields});
        fields.read("side", request.side);
        fields.read("align", request.align);
        fields.read("gap", request.gap);
    }

    const haylen::ui::PopupPlacement::Placement placement = haylen::ui::PopupPlacement::place(request);
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, placement.frame);
    lua_setfield(L, -2, "frame");
    lua::Stack::push(L, placement.side);
    lua_setfield(L, -2, "side");
    lua::Stack::push(L, placement.arrow);
    lua_setfield(L, -2, "arrow");
    return 1;
}

int UiBinding::safeAreaVisible(lua_State* L) {
    lua::Stack::push(L, getUi(L).isSafeAreaVisible());
    return 1;
}

// Sets the direction of the whole UI with `setDirection('leftToRight', 'rightToLeft' or 'auto')`, where `auto` follows the direction the current language declares.
int UiBinding::setDirection(lua_State* L) {
    getUi(L).setDirection(lua::Stack::read<haylen::text::Direction>(L, 1));
    return 0;
}

// Returns the direction that `setDirection` set for the whole UI.
int UiBinding::direction(lua_State* L) {
    lua::Stack::push(L, getUi(L).getDirection());
    return 1;
}

// Returns the direction the UI draws in, which an automatic direction takes from the language.
int UiBinding::resolvedDirection(lua_State* L) {
    lua::Stack::push(L, getUi(L).getContext().getDirection());
    return 1;
}

// Sets how large the interface draws with `setScaleMode('design' or 'physical')`.
int UiBinding::setScaleMode(lua_State* L) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 1);
    const std::optional<haylen::ui::Scaling::Mode> mode = haylen::core::EnumNames<haylen::ui::Scaling::Mode>::fromName(name);
    if (!mode) {
        throw std::runtime_error(std::format("The UI scale mode \"{}\" is unknown. It is \"design\" or \"physical\".", name));
    }

    haylen::ui::Ui& plugin = getUi(L);
    haylen::ui::Scaling scaling = plugin.getScaling();
    scaling.mode = *mode;
    plugin.setScaling(scaling);
    return 0;
}

int UiBinding::scaleMode(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::Scaling::Mode>::name(getUi(L).getScaling().mode));
    return 1;
}

int UiBinding::setScale(lua_State* L) {
    const auto factor = lua::Stack::read<float>(L, 1);
    if (!(factor >= haylen::ui::Scaling::kMinFactor && factor <= haylen::ui::Scaling::kMaxFactor)) {
        throw std::runtime_error("The UI scale must be from 0.25 to 4.");
    }

    haylen::ui::Ui& plugin = getUi(L);
    haylen::ui::Scaling scaling = plugin.getScaling();
    scaling.factor = factor;
    plugin.setScaling(scaling);
    return 0;
}

// Returns the factor that `setScale` set.
int UiBinding::scale(lua_State* L) {
    lua::Stack::push(L, getUi(L).getScaling().factor);
    return 1;
}

// Returns what one UI unit spans in the last frame as `{units, points}`, the design units and the points of the screen, which the physical mode derives from the density of the screen.
int UiBinding::scaling(lua_State* L) {
    const haylen::ui::Backend& backend = getUi(L).getBackend();
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, backend.getScale());
    lua_setfield(L, -2, "units");
    lua::Stack::push(L, backend.getPointsPerUnit());
    lua_setfield(L, -2, "points");
    return 1;
}

// Sets how much larger the text of the UI draws than its themes with `setTextScale(scale)`, or follows the text size of the system again with `setTextScale(nil)`.
int UiBinding::setTextScale(lua_State* L) {
    haylen::ui::Ui& plugin = getUi(L);
    if (lua_isnoneornil(L, 1)) {
        plugin.setTextScale(std::nullopt);
        return 0;
    }

    if (lua_type(L, 1) != LUA_TNUMBER) {
        throw std::runtime_error("The text scale of the UI is a number from 0.5 to 4. Leave it out to follow the text size of the system.");
    }

    const auto factor = lua::Stack::read<float>(L, 1);
    if (!(factor >= kMinimumTextScale && factor <= kMaximumTextScale)) {
        throw std::runtime_error("The text scale of the UI is a number from 0.5 to 4. Leave it out to follow the text size of the system.");
    }

    plugin.setTextScale(factor);
    return 0;
}

// Draws the theme in forced colors with `setForcedColors(colors)`, a table that gives each color the system forces, `canvas`, `canvasText`, `linkText`, `grayText`, `highlight`, `highlightText`, `buttonFace` and `buttonText`, or follows the system again with `setForcedColors(nil)`.
int UiBinding::setForcedColors(lua_State* L) {
    haylen::ui::Ui& plugin = getUi(L);
    if (lua_isnoneornil(L, 1)) {
        plugin.setForcedColors(std::nullopt);
        return 0;
    }

    if (lua_type(L, 1) != LUA_TTABLE) {
        throw std::runtime_error("The forced colors of the UI are a table of the eight colors that a system forces, such as {canvas = '#FF000000', canvasText = '#FFFFFFFF', ...}. Leave it out to follow the system.");
    }

    haylen::platform::SystemColors colors;
    for (const auto& [name, role] : haylen::core::EnumNames<haylen::platform::SystemColors::Role>::kNames) {
        const std::string field(name);
        if (lua_getfield(L, 1, field.c_str()) == LUA_TNIL) {
            throw std::runtime_error(std::format("The forced colors of the UI need the color \"{}\".", field));
        }

        colors.set(role, lua::Stack::read<haylen::math::Color>(L, -1));
        lua_pop(L, 1);
    }

    plugin.setForcedColors(colors);
    return 0;
}

// Returns the text scale that `setTextScale` set, or `nil` while the text follows the system.
int UiBinding::textScale(lua_State* L) {
    lua::Stack::push(L, getUi(L).getTextScale());
    return 1;
}

// Returns the text scale the UI draws with, which follows the text size of the system unless the app set one.
int UiBinding::resolvedTextScale(lua_State* L) {
    lua::Stack::push(L, getUi(L).getContext().getTextScale());
    return 1;
}

int UiBinding::setSafeAreaVisible(lua_State* L) {
    getUi(L).setSafeAreaVisible(lua::Stack::read<bool>(L, 1));
    return 0;
}

int UiBinding::kinds(lua_State* L) {
    lua::Stack::push(L, getUi(L).getComponents().getKinds());
    return 1;
}

int UiBinding::open(lua_State* L) {
    // clang-format off
    const auto functions = std::to_array<luaL_Reg>({
        {"mount", &lua::Binding::native<&mount>},
        {"node", &lua::Binding::native<&node>},
        {"setTheme", &lua::Binding::native<&setTheme>},
        {"themeToken", &lua::Binding::native<&themeToken>},
        {"theme", &lua::Binding::native<&theme>},
        {"themes", &lua::Binding::native<&themes>},
        {"loadTheme", &lua::Binding::native<&loadTheme>},
        {"addTheme", &lua::Binding::native<&addTheme>},
        {"addLanguageProvider", &lua::Binding::native<&LanguageProviderBinding::add>},
        {"addPropertyEditor", &lua::Binding::native<&PropertyEditorBinding::add>},
        {"addFilePreview", &lua::Binding::native<&FilePreviewBinding::add>},
        {"addComponent", &lua::Binding::native<&ComponentKindBinding::add>},
        {"newModel", &lua::Binding::native<&ModelBinding::create>},
        {"newSurface", &lua::Binding::native<&SurfaceBinding::create>},
        {"themeColor", &lua::Binding::native<&themeColor>},
        {"themeMetric", &lua::Binding::native<&themeMetric>},
        {"themeFont", &lua::Binding::native<&themeFont>},
        {"themeSurface", &lua::Binding::native<&themeSurface>},
        {"themeSound", &lua::Binding::native<&themeSound>},
        {"themeImageFilter", &lua::Binding::native<&themeImageFilter>},
        {"addImage", &lua::Binding::native<&addImage>},
        {"covering", &lua::Binding::native<&covering>},
        {"usingPointer", &lua::Binding::native<&usingPointer>},
        {"gestureDecisions", &lua::Binding::native<&gestureDecisions>},
        {"usingWheel", &lua::Binding::native<&usingWheel>},
        {"usingKeyboard", &lua::Binding::native<&usingKeyboard>},
        {"focused", &lua::Binding::native<&focused>},
        {"focusOwner", &lua::Binding::native<&focusOwner>},
        {"clearFocus", &lua::Binding::native<&clearFocus>},
        {"focusRingVisible", &lua::Binding::native<&focusRingVisible>},
        {"popupArea", &lua::Binding::native<&popupArea>},
        {"placePopup", &lua::Binding::native<&placePopup>},
        {"safeAreaVisible", &lua::Binding::native<&safeAreaVisible>},
        {"setSafeAreaVisible", &lua::Binding::native<&setSafeAreaVisible>},
        {"setDirection", &lua::Binding::native<&setDirection>},
        {"direction", &lua::Binding::native<&direction>},
        {"resolvedDirection", &lua::Binding::native<&resolvedDirection>},
        {"setScaleMode", &lua::Binding::native<&setScaleMode>},
        {"scaleMode", &lua::Binding::native<&scaleMode>},
        {"setScale", &lua::Binding::native<&setScale>},
        {"scale", &lua::Binding::native<&scale>},
        {"scaling", &lua::Binding::native<&scaling>},
        {"setTextScale", &lua::Binding::native<&setTextScale>},
        {"setForcedColors", &lua::Binding::native<&setForcedColors>},
        {"textScale", &lua::Binding::native<&textScale>},
        {"resolvedTextScale", &lua::Binding::native<&resolvedTextScale>},
        {"kinds", &lua::Binding::native<&kinds>},
        {"on", &lua::Binding::native<&on>},
        {nullptr, nullptr},
    });
    // clang-format on
    lua::Binding::newModule(L, functions.data());
    NavigationBinding::addTo(L, -1);
    InspectorBinding::addTo(L, -1);
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, &lua::Binding::native<&moduleIndex>);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    return 1;
}

void UiBinding::install(lua_State* L) {
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, kHandlersKey);
    lua::core::EventsBinding::addPayload<haylen::ui::Ui::GuiMounted>(&pushGuiEvent<haylen::ui::Ui::GuiMounted>);
    lua::core::EventsBinding::addPayload<haylen::ui::Ui::GuiUnmounted>(&pushGuiEvent<haylen::ui::Ui::GuiUnmounted>);
    TransformBinding::install(L);
    NodeBinding::install(L);
    ModelBinding::install(L);
    CollectionBinding::install(L);
    NavigationBinding::install(L);
    SurfaceBinding::install(L);
    // clang-format off
    lua::ClassBuilder<haylen::ui::Gui>(L)
        .function("set", &lua::Binding::native<&guiSet>)
        .function("replaceChildren", &lua::Binding::native<&guiReplaceChildren>)
        .function("setStyle", &lua::Binding::native<&guiSetStyle>)
        .function("get", &lua::Binding::native<&guiGet>)
        .function("has", &lua::Binding::native<&guiHas>)
        .function("bounds", &lua::Binding::native<&guiBounds>)
        .function("measure", &lua::Binding::native<&guiMeasure>)
        .function("hitTest", &lua::Binding::native<&guiHitTest>)
        .function("inspect", &lua::Binding::native<&InspectorBinding::inspectGui>)
        .function("inspectStyle", &lua::Binding::native<&InspectorBinding::inspectStyle>)
        .function("states", &lua::Binding::native<&guiStates>)
        .function("command", &lua::Binding::native<&guiCommand>)
        .function("describeElements", &lua::Binding::native<&DrawnElementsBinding::describe>)
        .function("removeHandler", &lua::Binding::native<&guiRemoveHandler>)
        .function("close", &lua::Binding::native<&guiClose>)
        .property("visible", &lua::Binding::native<&guiVisible>, &lua::Binding::native<&guiSetVisible>)
        .property("sharedFocus", &lua::Binding::native<&guiSharedFocus>, &lua::Binding::native<&guiSetSharedFocus>)
        .property("model", &lua::Binding::native<&guiModel>, &lua::Binding::native<&guiSetModel>)
        .property("mounted", &lua::Binding::native<&guiMounted>)
        .property("placement", &lua::Binding::native<&guiPlacement>)
        .function("anchorTo", &lua::Binding::native<&guiAnchorTo>)
        .property("anchor", &lua::Binding::native<&guiAnchor>)
        .function("transform", &lua::Binding::native<&guiTransform>)
        .function("node", &lua::Binding::native<&guiNode>)
        .function("collection", &lua::Binding::native<&guiCollection>)
        .install();
    // clang-format on
    lua::Binding::preload(L, "haylen.ui", &lua::Binding::native<&open>);
}

void UiBinding::deliverEvent(lua_State* L, haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event) {
    const lua::StackScope scope(L);
    pushRoot(L);
    lua_rawgetp(L, -1, &gui);
    if (!lua_istable(L, -1)) {
        return;
    }

    lua_getfield(L, -1, "handlers");
    lua::Stack::push(L, event.getId());
    if (lua_rawget(L, -2) != LUA_TTABLE) {
        return;
    }

    lua::Stack::push(L, event.getName());
    if (lua_rawget(L, -2) != LUA_TFUNCTION) {
        return;
    }

    pushEventTable(L, gui, event);
    lua::Runtime::protectedCall(L, 1, 0);
}

// Listeners, tweens and timers that the GUI owns end with it.
void UiBinding::forgetGui(lua_State* L, const haylen::ui::Gui& gui) {
    const lua::StackScope scope(L);
    pushRoot(L);
    if (!lua_istable(L, -1)) {
        return;
    }

    const int root = lua_gettop(L);
    if (lua_rawgetp(L, root, &gui) == LUA_TTABLE && lua_getfield(L, -1, "gui") == LUA_TUSERDATA) {
        lua::Owners::release(L, -1);
    }

    lua_pushnil(L);
    lua_rawsetp(L, root, &gui);
    CollectionBinding::forget(L, gui);
}

} // namespace haylen::lua::ui
