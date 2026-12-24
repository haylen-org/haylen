#include "development/HaltedStack.hpp"

#include <algorithm>
#include <format>
#include <string_view>
#include <utility>

#include "development/Evaluation.hpp"
#include "haylen/lua/Binding.hpp"

namespace haylen::lua::development {

HaltedStack::HaltedStack(lua_State* thread, int firstLevel, int& lastReference) : state(thread), first(firstLevel), references(lastReference) {
    lua_newtable(state);
    values = luaL_ref(state, LUA_REGISTRYINDEX);
}

HaltedStack::~HaltedStack() {
    luaL_unref(state, LUA_REGISTRYINDEX, values);
}

int HaltedStack::getDepth(lua_State* thread) {
    lua_Debug level{};
    int inside = 0;
    int outside = 1;
    while (lua_getstack(thread, outside - 1, &level) != 0) {
        inside = outside;
        outside *= 2;
    }

    while (outside - inside > 1) {
        const int middle = inside + (outside - inside) / 2;
        (lua_getstack(thread, middle - 1, &level) != 0 ? inside : outside) = middle;
    }

    return inside;
}

bool HaltedStack::findLevel(int frameId, lua_Debug& level) const {
    return frameId >= 1 && lua_getstack(state, first + frameId - 1, &level) != 0;
}

int HaltedStack::addHandle(Handle handle) {
    handles.emplace(++references, handle);
    return references;
}

int HaltedStack::storeValue(int index) {
    const int value = lua_absindex(state, index);
    lua_rawgeti(state, LUA_REGISTRYINDEX, values);
    lua_pushvalue(state, value);
    lua_rawseti(state, -2, ++valueCount);
    lua_pop(state, 1);
    return valueCount;
}

void HaltedStack::pushValue(int slot) {
    lua_rawgeti(state, LUA_REGISTRYINDEX, values);
    lua_rawgeti(state, -1, slot);
    lua_remove(state, -2);
}

bool HaltedStack::pushFunction(int frameId) {
    if (isKept()) {
        if (frameId < 1 || static_cast<std::size_t>(frameId) > kept.size()) {
            return false;
        }

        pushValue(kept[static_cast<std::size_t>(frameId) - 1].function);
        return true;
    }

    lua_Debug level{};
    return findLevel(frameId, level) && lua_getinfo(state, "f", &level) != 0;
}

// Names in parentheses are the temporaries of Lua.
void HaltedStack::visitLocals(int frameId, const LocalVisitor& visit) {
    if (isKept()) {
        for (const KeptLocal& local : kept[static_cast<std::size_t>(frameId) - 1].locals) {
            pushValue(local.slot);
            visit(local.name);
            lua_pop(state, 1);
        }

        return;
    }

    lua_Debug level{};
    if (!findLevel(frameId, level)) {
        return;
    }

    for (int slot = 1; const char* name = lua_getlocal(state, &level, slot); ++slot) {
        if (name[0] != '(') {
            visit(name);
        }

        lua_pop(state, 1);
    }

    for (int slot = -1; lua_getlocal(state, &level, slot) != nullptr; --slot) {
        visit("(vararg " + std::to_string(-slot) + ")");
        lua_pop(state, 1);
    }
}

// A stack that ran out of room is the error itself, such as a recursion that never ends, whose handler still has the room that Lua leaves for it.
bool HaltedStack::keep(lua_State* mainThread) {
    if (lua_checkstack(state, 8) == 0) {
        return false;
    }

    haylen::core::Json frames = getFrames(0, kMaxKeptFrames);
    std::vector<KeptFrame> taken;
    for (int frameId = 1; frameId <= static_cast<int>(frames.at("stackFrames").size()) && pushFunction(frameId); ++frameId) {
        KeptFrame frame{.function = storeValue(-1)};
        lua_pop(state, 1);
        visitLocals(frameId, [this, &frame](const std::string& name) { frame.locals.push_back({.name = name, .slot = storeValue(-1)}); });
        taken.push_back(std::move(frame));
    }

    keptFrames = std::move(frames);
    kept = std::move(taken);
    state = mainThread;
    return true;
}

std::string HaltedStack::describeFunction(const lua_Debug& level) {
    if (level.name != nullptr && level.name[0] != '\0') {
        return level.name;
    }

    if (std::string_view(level.what) == "main") {
        return "main chunk";
    }

    if (std::string_view(level.what) == "C") {
        return "[C]";
    }

    return "function <" + std::string(level.short_src) + ":" + std::to_string(level.linedefined) + ">";
}

// A frame of a file of the package names its package path, which the development server turns into the path on the machine of the developer, while code from a text, such as an evaluation, has a name alone.
haylen::core::Json HaltedStack::getFrames(int start, int levels) const {
    haylen::core::Json frames = haylen::core::Json::array();
    if (isKept()) {
        const haylen::core::Json& every = keptFrames.at("stackFrames");
        for (std::size_t index = static_cast<std::size_t>(std::max(start, 0)); index < every.size() && (levels <= 0 || static_cast<int>(frames.size()) < levels); ++index) {
            frames.push_back(every.at(index));
        }

        return {{"stackFrames", std::move(frames)}, {"totalFrames", every.size()}};
    }

    // A runaway recursion has hundreds of thousands of levels, and Lua walks the stack to each one, so only the frames asked for are read.
    const int total = std::max(getDepth(state) - first, 0);
    const int from = std::clamp(start, 0, total);
    const int count = std::min(total - from, levels > 0 ? std::min(levels, kMaxFrames) : kMaxFrames);
    lua_Debug level{};
    for (int frameId = from + 1; frameId <= from + count && findLevel(frameId, level); ++frameId) {
        lua_getinfo(state, "Sln", &level);
        haylen::core::Json frame{{"id", frameId}, {"name", describeFunction(level)}, {"line", std::max(level.currentline, 0)}, {"column", level.currentline > 0 ? 1 : 0}};
        if (level.source[0] == '@') {
            const std::string_view path(level.source + 1);
            frame["source"] = {{"name", std::string(path.substr(path.rfind('/') + 1))}, {"path", std::string(path)}};
        } else if (std::string_view(level.what) != "C") {
            frame["source"] = {{"name", level.short_src}};
        } else {
            frame["presentationHint"] = "subtle";
        }

        frames.push_back(std::move(frame));
    }

    return {{"stackFrames", std::move(frames)}, {"totalFrames", total}};
}

haylen::core::Json HaltedStack::getScopes(int frameId) {
    if (!pushFunction(frameId)) {
        return nullptr;
    }

    lua_pop(state, 1);
    return {{"scopes",
             {
                 {{"name", "Locals"}, {"presentationHint", "locals"}, {"variablesReference", addHandle({.kind = Kind::Locals, .frameId = frameId})}, {"expensive", false}},
                 {{"name", "Upvalues"}, {"variablesReference", addHandle({.kind = Kind::Upvalues, .frameId = frameId})}, {"expensive", false}},
                 {{"name", "Globals"}, {"variablesReference", addHandle({.kind = Kind::Globals, .frameId = frameId})}, {"expensive", true}},
             }}};
}

haylen::core::Json HaltedStack::getVariables(int reference, int start, int count) {
    const auto found = handles.find(reference);
    if (found == handles.end()) {
        return nullptr;
    }

    const Handle handle = found->second;
    std::vector<Child> children;
    listChildren(handle, children);

    // Locals and upvalues keep the order of the code, and the values of a table sort by their keys.
    if (handle.kind != Kind::Locals && handle.kind != Kind::Upvalues) {
        // clang-format off
        std::ranges::stable_sort(children, [](const Child& left, const Child& right) {
            if (left.numbered != right.numbered) {
                return left.numbered;
            }

            return left.numbered ? left.number < right.number : left.name < right.name;
        });
        // clang-format on
    }

    haylen::core::Json variables = haylen::core::Json::array();
    const int from = std::max(start, 0);
    const int limit = count > 0 ? count : kMaxChildren;
    for (int index = from; index < static_cast<int>(children.size()) && static_cast<int>(variables.size()) < limit; ++index) {
        variables.push_back(std::move(children[static_cast<std::size_t>(index)].variable));
    }

    if (const int hidden = static_cast<int>(children.size()) - from - limit; count <= 0 && hidden > 0) {
        variables.push_back({{"name", "(more)"}, {"value", std::to_string(hidden) + " more values do not show. Evaluate their keys to read them."}, {"variablesReference", 0}});
    }

    return {{"variables", std::move(variables)}};
}

void HaltedStack::listChildren(const Handle& handle, std::vector<Child>& children) {
    luaL_checkstack(state, 8, "The stack is too deep to inspect.");
    const int top = lua_gettop(state);
    if (handle.kind == Kind::Locals) {
        visitLocals(handle.frameId, [this, &children](const std::string& name) { children.push_back({.name = name, .variable = describe(name, -1)}); });
    } else if (handle.kind == Kind::Value) {
        pushValue(handle.slot);
        const int value = lua_gettop(state);
        if (lua_type(state, value) == LUA_TTABLE) {
            listTable(value, children);
        } else if (lua_type(state, value) == LUA_TUSERDATA) {
            listUserdata(value, children);
        } else if (lua_type(state, value) == LUA_TFUNCTION) {
            listUpvalues(value, children);
        }
    } else if (pushFunction(handle.frameId)) {
        const int function = lua_gettop(state);
        if (handle.kind == Kind::Upvalues) {
            listUpvalues(function, children);
        } else {
            pushGlobals(state, function);
            listTable(lua_gettop(state), children);
        }
    }

    lua_settop(state, top);
}

// The upvalue `_ENV` holds the globals of the function, which the scope of the globals shows.
void HaltedStack::listUpvalues(int function, std::vector<Child>& children) {
    for (int slot = 1; const char* name = lua_getupvalue(state, function, slot); ++slot) {
        const std::string text = name[0] == '\0' ? "(upvalue " + std::to_string(slot) + ")" : name;
        if (text != "_ENV") {
            children.push_back({.name = text, .variable = describe(text, -1)});
        }

        lua_pop(state, 1);
    }
}

void HaltedStack::listTable(int table, std::vector<Child>& children) {
    if (lua_getmetatable(state, table) != 0) {
        children.push_back({.name = "(metatable)", .variable = describe("(metatable)", -1)});
        lua_pop(state, 1);
    }

    lua_pushnil(state);
    while (lua_next(state, table) != 0) {
        Child child{.numbered = lua_isinteger(state, -2) != 0, .name = describeKey(state, -2)};
        if (child.numbered) {
            child.number = lua_tointeger(state, -2);
        }

        child.variable = describe(child.name, -1);
        children.push_back(std::move(child));
        lua_pop(state, 1);
    }
}

// An object of a bound type lists the properties that its type declares, which the native getters of its binding read, so no code of the app runs.
void HaltedStack::listUserdata(int userdata, std::vector<Child>& children) {
    if (lua_getmetatable(state, userdata) != 0) {
        children.push_back({.name = "(metatable)", .variable = describe("(metatable)", -1)});
        lua_pushliteral(state, "__properties");

        if (lua_rawget(state, -2) == LUA_TTABLE) {
            listProperties(userdata, lua_gettop(state), children);
        }

        lua_pop(state, 2);
    }

    for (int slot = 1; lua_getiuservalue(state, userdata, slot) != LUA_TNONE; ++slot) {
        const std::string name = "(user value " + std::to_string(slot) + ")";
        children.push_back({.name = name, .variable = describe(name, -1)});
        lua_pop(state, 1);
    }

    lua_pop(state, 1);
}

void HaltedStack::listProperties(int userdata, int getters, std::vector<Child>& children) {
    lua_pushnil(state);
    while (lua_next(state, getters) != 0) {
        if (lua_type(state, -2) != LUA_TSTRING || lua_iscfunction(state, -1) == 0) {
            lua_pop(state, 1);
            continue;
        }

        const std::string name = lua_tostring(state, -2);
        lua_pushvalue(state, userdata);
        lua_pushvalue(state, -3);

        if (lua_pcall(state, 2, 1, 0) == LUA_OK) {
            children.push_back({.name = name, .variable = describe(name, -1)});
        } else {
            children.push_back({.name = name, .variable = {{"name", name}, {"value", "(" + Evaluation::describeError(state, -1) + ")"}, {"variablesReference", 0}}});
        }

        lua_pop(state, 1);
    }
}

void HaltedStack::pushGlobals(lua_State* L, int function) {
    for (int slot = 1; const char* name = lua_getupvalue(L, function, slot); ++slot) {
        if (std::string_view(name) == "_ENV") {
            return;
        }

        lua_pop(L, 1);
    }

    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
}

haylen::core::Json HaltedStack::describe(const std::string& name, int index) {
    const int value = lua_absindex(state, index);
    haylen::core::Json variable{{"name", name}, {"value", formatValue(state, value)}, {"type", luaL_typename(state, value)}, {"variablesReference", 0}};
    const int type = lua_type(state, value);
    if (type == LUA_TTABLE || type == LUA_TUSERDATA || (type == LUA_TFUNCTION && lua_getupvalue(state, value, 1) != nullptr)) {
        if (type == LUA_TFUNCTION) {
            lua_pop(state, 1);
        }

        const int slot = storeValue(value);
        variable["variablesReference"] = addHandle({.kind = Kind::Value, .slot = slot});
    }

    return variable;
}

// A copy of a number turns into its text the way Lua prints it, and the name of a type comes from the field `__name` of its metatable, read raw.
std::string HaltedStack::formatValue(lua_State* L, int index) {
    const int value = lua_absindex(L, index);
    switch (lua_type(L, value)) {
    case LUA_TNIL:
        return "nil";
    case LUA_TBOOLEAN:
        return lua_toboolean(L, value) != 0 ? "true" : "false";
    case LUA_TNUMBER: {
        lua_pushvalue(L, value);
        std::string text = lua_tostring(L, -1);
        lua_pop(L, 1);
        return text;
    }
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char* text = lua_tolstring(L, value, &length);
        if (length > kMaxText) {
            return quote({text, kMaxText}) + "... (" + std::to_string(length) + " bytes)";
        }

        return quote({text, length});
    }
    default:
        break;
    }

    std::string kind = luaL_typename(L, value);
    if (lua_getmetatable(L, value) != 0) {
        lua_pushliteral(L, "__name");
        if (lua_rawget(L, -2) == LUA_TSTRING) {
            kind = lua_tostring(L, -1);
        }

        lua_pop(L, 2);
    }

    if (lua_type(L, value) == LUA_TFUNCTION) {
        lua_Debug info{};
        lua_pushvalue(L, value);
        lua_getinfo(L, ">S", &info);
        if (std::string_view(info.what) != "C") {
            return "function: " + std::string(info.short_src) + ":" + std::to_string(info.linedefined);
        }
    }

    return std::format("{}: {}", kind, lua_topointer(L, value));
}

std::string HaltedStack::describeKey(lua_State* L, int index) {
    const int key = lua_absindex(L, index);
    if (lua_type(L, key) == LUA_TSTRING) {
        return lua_tostring(L, key);
    }

    return "[" + formatValue(L, key) + "]";
}

std::string HaltedStack::quote(std::string_view text) {
    std::string quoted = "\"";
    for (const char character : text) {
        if (character == '"' || character == '\\') {
            quoted += '\\';
            quoted += character;
        } else if (character == '\n') {
            quoted += "\\n";
        } else if (character == '\r') {
            quoted += "\\r";
        } else if (character == '\t') {
            quoted += "\\t";
        } else {
            quoted += character;
        }
    }

    return quoted + "\"";
}

// The names of the frame go into the environment from the outside in, so a local shadows an upvalue of the same name and a later local an earlier one. A name whose value is nil still belongs to the frame, so it never reads the global of the same name.
bool HaltedStack::pushEnvironment(int frameId) {
    luaL_checkstack(state, 10, "The stack is too deep to evaluate in.");
    if (!pushFunction(frameId)) {
        return false;
    }

    const int function = lua_gettop(state);
    lua_newtable(state);
    const int environment = lua_gettop(state);
    lua_newtable(state);
    const int names = lua_gettop(state);
    // clang-format off
    const auto add = [this, environment, names](const std::string& name) {
        if (name.front() == '(') {
            return;
        }

        lua_pushstring(state, name.c_str());
        lua_pushboolean(state, 1);
        lua_rawset(state, names);
        lua_pushstring(state, name.c_str());
        lua_pushvalue(state, -2);
        lua_rawset(state, environment);
    };
    // clang-format on

    for (int slot = 1; const char* name = lua_getupvalue(state, function, slot); ++slot) {
        if (name[0] != '\0' && std::string_view(name) != "_ENV") {
            add(name);
        }

        lua_pop(state, 1);
    }

    visitLocals(frameId, add);

    lua_createtable(state, 0, 2);
    lua_pushvalue(state, names);
    pushGlobals(state, function);
    lua_pushcclosure(state, &Binding::native<&readName>, 2);
    lua_setfield(state, -2, "__index");
    lua_pushvalue(state, names);
    pushGlobals(state, function);
    lua_pushcclosure(state, &Binding::native<&writeName>, 2);
    lua_setfield(state, -2, "__newindex");
    lua_setmetatable(state, environment);
    lua_settop(state, environment);
    lua_remove(state, function);
    return true;
}

int HaltedStack::readName(lua_State* L) {
    lua_pushvalue(L, 2);
    if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushvalue(L, 2);
    lua_gettable(L, lua_upvalueindex(2));
    return 1;
}

int HaltedStack::writeName(lua_State* L) {
    lua_pushvalue(L, 2);
    if (lua_rawget(L, lua_upvalueindex(1)) != LUA_TNIL) {
        lua_settop(L, 3);
        lua_rawset(L, 1);
        return 0;
    }

    lua_settop(L, 3);
    lua_settable(L, lua_upvalueindex(2));
    return 0;
}

} // namespace haylen::lua::development
