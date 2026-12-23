#include "ui/CollectionBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "toolkit/StackScope.hpp"
#include "ui/ScriptedItemSource.hpp"
#include "ui/ScriptedPageSource.hpp"
#include "ui/TransformBinding.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

bool CollectionBinding::pushEntry(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::Collection& collection, bool create) {
    lua_getfield(L, LUA_REGISTRYINDEX, kValuesKey);
    if (lua_rawgetp(L, -1, &gui) != LUA_TTABLE) {
        lua_pop(L, 1);
        if (!create) {
            lua_pop(L, 1);
            return false;
        }

        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_rawsetp(L, -3, &gui);
    }

    if (lua_rawgetp(L, -1, &collection) != LUA_TTABLE) {
        lua_pop(L, 1);
        if (!create) {
            lua_pop(L, 2);
            return false;
        }

        lua_createtable(L, 0, 6);
        lua::Stack::push(L, collection.getId());
        lua_setfield(L, -2, "id");
        lua_newtable(L);
        lua_setfield(L, -2, "binders");
        lua_pushvalue(L, -1);
        lua_rawsetp(L, -3, &collection);
    }

    lua_replace(L, -3);
    lua_pop(L, 1);
    return true;
}

void CollectionBinding::pushValue(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::Collection& collection, const char* field) {
    if (!pushEntry(L, gui, collection, false)) {
        lua_pushnil(L);
        return;
    }

    lua_getfield(L, -1, field);
    lua_remove(L, -2);
}

void CollectionBinding::setValue(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::Collection& collection, const char* field, int value) {
    const int stored = value == 0 ? 0 : lua_absindex(L, value);
    static_cast<void>(pushEntry(L, gui, collection, true));
    if (stored == 0) {
        lua_pushnil(L);
    } else {
        lua_pushvalue(L, stored);
    }

    lua_setfield(L, -2, field);
    lua_pop(L, 1);
}

void CollectionBinding::pushPage(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::Collection& collection, std::size_t page) {
    pushValue(L, gui, collection, "pages");
    if (lua_istable(L, -1)) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(page + 1));
        lua_remove(L, -2);
    }
}

// A page that arrives once the GUI was forgotten, such as the answer of a promise after an unmount, stores nothing, so the values of the GUI never come back.
void CollectionBinding::setPage(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::Collection& collection, std::size_t page, int list) {
    const int stored = list == 0 ? 0 : lua_absindex(L, list);
    const lua::StackScope scope(L);

    if (!pushEntry(L, gui, collection, false)) {
        return;
    }

    if (lua_getfield(L, -1, "pages") != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, "pages");
    }

    if (stored == 0) {
        lua_pushnil(L);
    } else {
        lua_pushvalue(L, stored);
    }

    lua_rawseti(L, -2, static_cast<lua_Integer>(page + 1));
}

std::pair<std::string, std::string> CollectionBinding::readItem(lua_State* L, int table, std::size_t position, const haylen::ui::Collection& collection) {
    const int item = lua_absindex(L, table);
    const std::string where = "The item at index " + std::to_string(position) + " of the collection \"" + collection.getId() + "\" ";
    if (lua_type(L, item) != LUA_TTABLE) {
        throw std::invalid_argument(where + "must be a table.");
    }

    lua_pushliteral(L, "id");
    const bool named = lua_rawget(L, item) == LUA_TSTRING && lua_rawlen(L, -1) > 0;
    std::string id = named ? lua::Stack::read<std::string>(L, -1) : std::string();
    lua_pop(L, 1);

    if (!named) {
        throw std::invalid_argument(where + "needs a non-empty string id.");
    }

    lua_pushliteral(L, "type");
    const int kind = lua_rawget(L, item);
    if (kind != LUA_TNIL && kind != LUA_TSTRING) {
        throw std::invalid_argument("The type of the item \"" + id + "\" of the collection \"" + collection.getId() + "\" must be a string.");
    }

    std::string type = kind == LUA_TSTRING ? lua::Stack::read<std::string>(L, -1) : std::string();
    lua_pop(L, 1);
    collection.checkType(id, type);
    return {std::move(id), std::move(type)};
}

void CollectionBinding::forget(lua_State* L, const haylen::ui::Gui& gui) {
    lua_getfield(L, LUA_REGISTRYINDEX, kValuesKey);
    lua_pushnil(L);
    lua_rawsetp(L, -2, &gui);
    lua_pop(L, 1);
}

// The entries are keyed by the address of their collection, which the GUI finds again by id while the node lives.
void CollectionBinding::prune(lua_State* L, const haylen::ui::Gui& gui) {
    const lua::StackScope scope(L);
    lua_getfield(L, LUA_REGISTRYINDEX, kValuesKey);
    if (lua_rawgetp(L, -1, &gui) != LUA_TTABLE) {
        return;
    }

    const int entries = lua_gettop(L);
    std::vector<const void*> stale;
    lua_pushnil(L);
    while (lua_next(L, entries) != 0) {
        lua_getfield(L, -1, "id");
        const haylen::ui::Component* found = gui.find(lua::Stack::read<std::string_view>(L, -1));
        if (found != lua_touserdata(L, -3)) {
            stale.push_back(lua_touserdata(L, -3));
        }

        lua_pop(L, 2);
    }

    for (const void* key : stale) {
        lua_pushnil(L);
        lua_rawsetp(L, entries, key);
    }
}

void CollectionBinding::push(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui, haylen::ui::Collection& collection) {
    static_cast<void>(pushEntry(L, *gui, collection, true));
    if (lua_getfield(L, -1, "handle") == LUA_TUSERDATA) {
        lua_remove(L, -2);
        return;
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<Handle>(L, Handle{.gui = gui, .collection = &collection, .id = collection.getId()});
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, "handle");
    lua_remove(L, -2);
}

std::shared_ptr<haylen::ui::Gui> CollectionBinding::checkGui(lua_State* L) {
    const Handle& handle = lua::Userdata::check<Handle>(L, 1);
    std::shared_ptr<haylen::ui::Gui> gui = handle.gui.lock();
    if (!gui || !lua::Runtime::getEngine(L).getService<haylen::ui::Ui>().isMounted(*gui)) {
        throw std::runtime_error("The GUI is not mounted.");
    }

    if (gui->find(handle.id) != handle.collection) {
        throw std::runtime_error(std::format("This \"{}\" was already released.", lua::Type<Handle>::kName));
    }

    return gui;
}

haylen::ui::Collection& CollectionBinding::check(lua_State* L) {
    static_cast<void>(checkGui(L));
    return *lua::Userdata::check<Handle>(L, 1).collection;
}

std::size_t CollectionBinding::readIndex(lua_State* L, int index, const haylen::ui::Collection& collection, std::size_t limit) {
    const auto value = static_cast<lua_Integer>(luaL_checkinteger(L, index));
    if (value < 1 || static_cast<std::size_t>(value) > limit) {
        throw std::runtime_error(std::format("The index {} is outside the items of the collection \"{}\", which holds {}.", value, collection.getId(), collection.getCount()));
    }

    return static_cast<std::size_t>(value - 1);
}

// A target is the id of an item or its index from 1.
std::size_t CollectionBinding::readTarget(lua_State* L, int index, const haylen::ui::Collection& collection) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        return readIndex(L, index, collection, collection.getCount());
    }

    const std::string id = lua::Stack::read<std::string>(L, index);
    const std::optional<std::size_t> found = collection.findItem(id);
    if (!found) {
        throw std::runtime_error(std::format("The collection \"{}\" has no item with the id \"{}\".", collection.getId(), id));
    }

    return *found;
}

void CollectionBinding::checkUnbound(const haylen::ui::Collection& collection) {
    if (collection.isBusy()) {
        throw std::runtime_error(std::format("The collection \"{}\" cannot change its items while it binds cells or loads them.", collection.getId()));
    }
}

ScriptedItemSource& CollectionBinding::requireList(haylen::ui::Collection& collection) {
    checkUnbound(collection);
    if (std::dynamic_pointer_cast<ScriptedPageSource>(collection.getSource())) {
        throw std::runtime_error(std::format("The collection \"{}\" pages its items, so it changes them with \"setPages\".", collection.getId()));
    }

    auto* list = dynamic_cast<ScriptedItemSource*>(collection.getSource().get());
    if (list == nullptr) {
        throw std::runtime_error(std::format("The collection \"{}\" has no list of items. Give it one with \"setItems\".", collection.getId()));
    }

    return *list;
}

void CollectionBinding::pushItem(lua_State* L, const haylen::ui::Collection& collection, std::size_t index) {
    if (const auto* list = dynamic_cast<const ScriptedItemSource*>(collection.getSource().get())) {
        list->pushItem(L, index);
    } else if (const auto* pages = dynamic_cast<const ScriptedPageSource*>(collection.getSource().get())) {
        pages->pushItem(L, index);
    } else {
        lua_pushnil(L);
    }
}

void CollectionBinding::pushCell(lua_State* L, const haylen::ui::Gui& gui, haylen::ui::CollectionCell& cell) {
    lua::Userdata::emplace<CellHandle>(L, CellHandle{.gui = &gui, .cell = cell.weak_from_this(), .generation = cell.getGeneration(), .item = cell.getItem()});
}

haylen::ui::CollectionCell& CollectionBinding::checkCell(lua_State* L) {
    const CellHandle& handle = lua::Userdata::check<CellHandle>(L, 1);
    const std::shared_ptr<haylen::ui::CollectionCell> cell = handle.cell.lock();
    if (!cell || cell->getGeneration() != handle.generation) {
        throw std::runtime_error(std::format("This cell no longer shows the item \"{}\".", handle.item));
    }

    return *cell;
}

haylen::ui::Context& CollectionBinding::getCellContext(lua_State* L) {
    return UiBinding::getUi(L).getContext(*lua::Userdata::check<CellHandle>(L, 1).gui);
}

void CollectionBinding::callBinder(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::Collection& collection, const std::string& type, haylen::ui::CollectionCell& cell, std::size_t index) {
    const lua::StackScope scope(L);
    pushValue(L, gui, collection, "binders");
    if (!lua_istable(L, -1) || lua_getfield(L, -1, type.c_str()) != LUA_TFUNCTION) {
        return;
    }

    pushCell(L, gui, cell);
    pushItem(L, collection, index);
    lua_pushinteger(L, static_cast<lua_Integer>(index + 1));
    lua::Runtime::protectedCall(L, 3, 0);
}

// The same list changed in place, or another list, compares with the items shown before by id.
int CollectionBinding::setItems(lua_State* L) {
    const std::shared_ptr<haylen::ui::Gui> gui = checkGui(L);
    haylen::ui::Collection& collection = check(L);
    luaL_checktype(L, 2, LUA_TTABLE);
    checkUnbound(collection);

    if (const auto list = std::dynamic_pointer_cast<ScriptedItemSource>(collection.getSource())) {
        list->assign(L, 2);
        return 0;
    }

    auto created = std::make_shared<ScriptedItemSource>(L, *gui, collection);
    created->assign(L, 2);
    collection.setSource(created);
    setValue(L, *gui, collection, "load", 0);
    setValue(L, *gui, collection, "pages", 0);
    return 0;
}

// A second call with the same loader keeps the pages it loaded, and another loader starts over.
int CollectionBinding::setPages(lua_State* L) {
    const std::shared_ptr<haylen::ui::Gui> gui = checkGui(L);
    haylen::ui::Collection& collection = check(L);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kPageFields});
    checkUnbound(collection);

    if (lua_getfield(L, 2, "count") == LUA_TNIL) {
        throw std::runtime_error("The option \"count\" is required.");
    }

    lua_pop(L, 1);
    ScriptedPageSource::Options options;
    lua_Integer count = 0;
    lua_Integer pageSize = static_cast<lua_Integer>(options.pageSize);
    lua_Integer maxPages = static_cast<lua_Integer>(options.maxPages);
    fields.read("count", count);
    fields.read("pageSize", pageSize);
    fields.read("maxPages", maxPages);
    if (count < 0 || count > ScriptedPageSource::kMaxCount) {
        throw std::runtime_error(std::format("The option \"count\" must be from 0 to {}.", ScriptedPageSource::kMaxCount));
    }

    if (pageSize < 1 || maxPages < 1) {
        throw std::runtime_error(std::format("The option \"{}\" must be at least 1.", pageSize < 1 ? "pageSize" : "maxPages"));
    }

    options = {.count = static_cast<std::size_t>(count), .pageSize = static_cast<std::size_t>(pageSize), .maxPages = static_cast<std::size_t>(maxPages)};

    if (lua_getfield(L, 2, "load") != LUA_TFUNCTION) {
        throw std::runtime_error("The option \"load\" must be a function.");
    }

    const int load = lua_gettop(L);
    pushValue(L, *gui, collection, "load");
    const bool sameLoader = lua_rawequal(L, -1, load) != 0;
    lua_pop(L, 1);

    if (const auto pages = std::dynamic_pointer_cast<ScriptedPageSource>(collection.getSource()); pages && sameLoader) {
        pages->configure(options);
        return 0;
    }

    auto created = std::make_shared<ScriptedPageSource>(L, *gui, collection);
    setValue(L, *gui, collection, "load", load);
    lua_newtable(L);
    setValue(L, *gui, collection, "pages", -1);
    setValue(L, *gui, collection, "items", 0);
    created->configure(options);
    collection.setSource(created);
    return 0;
}

int CollectionBinding::insert(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    ScriptedItemSource& list = requireList(collection);
    const std::size_t index = readIndex(L, 2, collection, collection.getCount() + 1);
    luaL_checktype(L, 3, LUA_TTABLE);
    list.insert(L, index, 3);
    return 0;
}

int CollectionBinding::remove(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    ScriptedItemSource& list = requireList(collection);
    const std::size_t index = readIndex(L, 2, collection, collection.getCount());
    const lua_Integer count = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, count >= 1, 3, "the count must be at least 1");
    list.remove(L, index, static_cast<std::size_t>(count));
    return 0;
}

int CollectionBinding::move(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    ScriptedItemSource& list = requireList(collection);
    const std::size_t from = readIndex(L, 2, collection, collection.getCount());
    const std::size_t to = readIndex(L, 3, collection, collection.getCount());
    if (from != to) {
        list.move(L, from, to);
    }

    return 0;
}

int CollectionBinding::replace(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    ScriptedItemSource& list = requireList(collection);
    const std::size_t index = readIndex(L, 2, collection, collection.getCount());
    list.replace(L, index, 3);
    return 0;
}

// The target is an id, an index or a list of them.
int CollectionBinding::reload(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    ScriptedItemSource& list = requireList(collection);
    if (lua_type(L, 2) != LUA_TTABLE) {
        list.reload(L, readTarget(L, 2, collection));
        return 0;
    }

    const auto length = static_cast<lua_Integer>(lua_rawlen(L, 2));
    for (lua_Integer position = 1; position <= length; ++position) {
        lua_rawgeti(L, 2, position);
        list.reload(L, readTarget(L, -1, collection));
        lua_pop(L, 1);
    }

    return 0;
}

// The binder of a type runs with the cell, the item table and the index of every item the type binds, and `nil` removes it.
int CollectionBinding::setBinder(lua_State* L) {
    const std::shared_ptr<haylen::ui::Gui> gui = checkGui(L);
    haylen::ui::Collection& collection = check(L);
    const std::string type = lua::Stack::read<std::string>(L, 2);
    if (lua_isnoneornil(L, 3)) {
        collection.setBinder(type, {});
        pushValue(L, *gui, collection, "binders");
        lua_pushnil(L);
        lua_setfield(L, -2, type.c_str());
        return 0;
    }

    luaL_checktype(L, 3, LUA_TFUNCTION);
    lua_State* main = lua::Runtime::getMainThread(L);
    const haylen::ui::Gui* owner = gui.get();
    const haylen::ui::Collection* shown = &collection;

    // clang-format off
    collection.setBinder(type, [main, owner, shown, type](haylen::ui::CollectionCell& cell, std::size_t index) {
        callBinder(main, *owner, *shown, type, cell, index);
    });
    // clang-format on

    pushValue(L, *gui, collection, "binders");
    lua_pushvalue(L, 3);
    lua_setfield(L, -2, type.c_str());
    return 0;
}

int CollectionBinding::scrollTo(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    const std::size_t index = readTarget(L, 2, collection);
    haylen::ui::Collection::ScrollRequest request;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kScrollFields});
        if (lua_getfield(L, 3, "align") != LUA_TNIL) {
            const std::string_view name = lua_type(L, -1) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, -1) : std::string_view();
            const std::optional<haylen::ui::Collection::ScrollAlign> found = haylen::core::EnumNames<haylen::ui::Collection::ScrollAlign>::fromName(name);
            if (!found) {
                throw std::runtime_error("The option \"align\" must be \"nearest\", \"start\", \"center\" or \"end\".");
            }

            request.align = *found;
        }

        lua_pop(L, 1);
        fields.read("offset", request.offset);
        fields.read("animated", request.animated);
    }

    collection.scrollTo(index, request);
    return 0;
}

int CollectionBinding::scrollBy(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    const double distance = luaL_checknumber(L, 2);
    bool animated = true;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kAnimationFields});
        fields.read("animated", animated);
    }

    collection.scrollBy(distance, animated);
    return 0;
}

int CollectionBinding::focus(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    collection.focusItem(readTarget(L, 2, collection));
    return 0;
}

int CollectionBinding::indexOf(lua_State* L) {
    const haylen::ui::Collection& collection = check(L);
    const std::optional<std::size_t> index = collection.findItem(lua::Stack::read<std::string_view>(L, 2));
    if (index) {
        lua_pushinteger(L, static_cast<lua_Integer>(*index + 1));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int CollectionBinding::cellOf(lua_State* L) {
    const std::shared_ptr<haylen::ui::Gui> gui = checkGui(L);
    const haylen::ui::Collection& collection = check(L);
    if (haylen::ui::CollectionCell* cell = collection.findCell(readTarget(L, 2, collection))) {
        pushCell(L, *gui, *cell);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int CollectionBinding::visibleRange(lua_State* L) {
    const std::optional<std::pair<std::size_t, std::size_t>> range = check(L).getVisibleRange();
    if (!range) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(range->first + 1));
    lua_pushinteger(L, static_cast<lua_Integer>(range->second + 1));
    return 2;
}

int CollectionBinding::save(lua_State* L) {
    const haylen::ui::Collection::State state = check(L).save();
    lua_createtable(L, 0, 3);
    if (!state.item.empty()) {
        lua::Stack::push(L, state.item);
        lua_setfield(L, -2, "item");
    }

    lua_pushnumber(L, state.distance);
    lua_setfield(L, -2, "distance");
    if (!state.focused.empty()) {
        lua::Stack::push(L, state.focused);
        lua_setfield(L, -2, "focused");
    }

    return 1;
}

int CollectionBinding::restore(lua_State* L) {
    haylen::ui::Collection& collection = check(L);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kStateFields});
    haylen::ui::Collection::State state;
    fields.read("item", state.item);
    fields.read("distance", state.distance);
    fields.read("focused", state.focused);
    collection.restore(state);
    return 0;
}

int CollectionBinding::count(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getCount()));
    return 1;
}

int CollectionBinding::scrollOffset(lua_State* L) {
    lua_pushnumber(L, check(L).getScrollOffset());
    return 1;
}

int CollectionBinding::setScrollOffset(lua_State* L) {
    check(L).setScrollOffset(luaL_checknumber(L, 3));
    return 0;
}

int CollectionBinding::contentLength(lua_State* L) {
    lua_pushnumber(L, check(L).getContentLength());
    return 1;
}

int CollectionBinding::viewportLength(lua_State* L) {
    lua_pushnumber(L, check(L).getViewportLength());
    return 1;
}

int CollectionBinding::focusedItem(lua_State* L) {
    const haylen::ui::Collection& collection = check(L);
    const std::optional<std::size_t> index = collection.getFocusedIndex();
    if (!index || *index >= collection.getCount()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, collection.getSource()->getId(*index));
    return 1;
}

int CollectionBinding::selected(lua_State* L) {
    const haylen::ui::Collection& collection = check(L);
    const std::vector<std::size_t> indices = collection.getSelected();
    lua_createtable(L, static_cast<int>(indices.size()), 0);
    lua_Integer position = 0;
    for (const std::size_t index : indices) {
        lua::Stack::push(L, collection.getSource()->getId(index));
        lua_rawseti(L, -2, ++position);
    }

    return 1;
}

int CollectionBinding::cellSet(lua_State* L) {
    haylen::ui::CollectionCell& cell = checkCell(L);
    luaL_checktype(L, 3, LUA_TTABLE);
    cell.set(lua::Stack::read<std::string_view>(L, 2), lua::JsonConverter::read(L, 3));
    return 0;
}

int CollectionBinding::cellTransform(lua_State* L) {
    haylen::ui::CollectionCell& cell = checkCell(L);
    TransformBinding::push(L, cell.getTransform(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int CollectionBinding::cellCommand(lua_State* L) {
    haylen::ui::CollectionCell& cell = checkCell(L);
    const auto part = lua::Stack::read<std::string_view>(L, 2);
    const auto name = lua::Stack::read<std::string_view>(L, 3);
    const haylen::core::Json arguments = lua_isnoneornil(L, 4) ? haylen::core::Json::object() : lua::JsonConverter::read(L, 4);
    cell.command(getCellContext(L), part, name, arguments);
    return 0;
}

// Returns where the cell or a part of it drew in the last frame, in the design coordinates of screen canvases like `gui:bounds`, or `nil`.
int CollectionBinding::cellBounds(lua_State* L) {
    haylen::ui::CollectionCell& cell = checkCell(L);
    const haylen::ui::Context& context = getCellContext(L);
    std::optional<std::string_view> part;
    if (!lua_isnoneornil(L, 2)) {
        part = lua::Stack::read<std::string_view>(L, 2);
    }

    const std::optional<haylen::math::Rect2D> bounds = cell.getBounds(context, part);
    if (!bounds || bounds->isEmpty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, context.toDesign(*bounds));
    return 1;
}

int CollectionBinding::cellItem(lua_State* L) {
    lua::Stack::push(L, checkCell(L).getItem());
    return 1;
}

int CollectionBinding::cellIndex(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkCell(L).getIndex() + 1));
    return 1;
}

int CollectionBinding::cellType(lua_State* L) {
    lua::Stack::push(L, checkCell(L).getType());
    return 1;
}

int CollectionBinding::cellBound(lua_State* L) {
    const CellHandle& handle = lua::Userdata::check<CellHandle>(L, 1);
    const std::shared_ptr<haylen::ui::CollectionCell> cell = handle.cell.lock();
    lua::Stack::push(L, cell != nullptr && cell->getGeneration() == handle.generation);
    return 1;
}

void CollectionBinding::install(lua_State* L) {
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, kValuesKey);
    // clang-format off
    lua::ClassBuilder<Handle>(L)
        .function("setItems", &lua::Binding::native<&setItems>)
        .function("setPages", &lua::Binding::native<&setPages>)
        .function("insert", &lua::Binding::native<&insert>)
        .function("remove", &lua::Binding::native<&remove>)
        .function("move", &lua::Binding::native<&move>)
        .function("replace", &lua::Binding::native<&replace>)
        .function("reload", &lua::Binding::native<&reload>)
        .function("setBinder", &lua::Binding::native<&setBinder>)
        .function("scrollTo", &lua::Binding::native<&scrollTo>)
        .function("scrollBy", &lua::Binding::native<&scrollBy>)
        .function("focus", &lua::Binding::native<&focus>)
        .function("indexOf", &lua::Binding::native<&indexOf>)
        .function("cellOf", &lua::Binding::native<&cellOf>)
        .function("visibleRange", &lua::Binding::native<&visibleRange>)
        .function("save", &lua::Binding::native<&save>)
        .function("restore", &lua::Binding::native<&restore>)
        .property("count", &lua::Binding::native<&count>)
        .property("scrollOffset", &lua::Binding::native<&scrollOffset>, &lua::Binding::native<&setScrollOffset>)
        .property("contentLength", &lua::Binding::native<&contentLength>)
        .property("viewportLength", &lua::Binding::native<&viewportLength>)
        .property("focusedItem", &lua::Binding::native<&focusedItem>)
        .property("selected", &lua::Binding::native<&selected>)
        .install();

    lua::ClassBuilder<CellHandle>(L)
        .function("set", &lua::Binding::native<&cellSet>)
        .function("transform", &lua::Binding::native<&cellTransform>)
        .function("command", &lua::Binding::native<&cellCommand>)
        .function("bounds", &lua::Binding::native<&cellBounds>)
        .property("item", &lua::Binding::native<&cellItem>)
        .property("index", &lua::Binding::native<&cellIndex>)
        .property("type", &lua::Binding::native<&cellType>)
        .property("bound", &lua::Binding::native<&cellBound>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::ui
