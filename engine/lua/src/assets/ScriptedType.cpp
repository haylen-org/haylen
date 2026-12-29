#include "assets/ScriptedType.hpp"

#include <lua.hpp>

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "assets/ScriptedAsset.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::assets {

// The reads raise Lua errors for a value of the wrong kind, so the fields leave the stack one by one instead of through a scope.
ScriptedType::ScriptedType(lua_State* L, int typeIndex, int ownerIndex, haylen::core::Lifetime scripts) : main(lua::Runtime::getMainThread(L)) {
    const int table = lua_absindex(L, typeIndex);
    if (lua_getfield(L, table, "name") != LUA_TSTRING) {
        throw std::invalid_argument("An asset type of Lua needs its \"name\", the name that its loads give it.");
    }

    name = lua::Stack::read<std::string>(L, -1);
    haylen::core::BuiltInName::refuse(name);
    lua_pop(L, 1);
    extensions = readNames(L, table, "extensions");
    options = readNames(L, table, "options");

    if (lua_getfield(L, table, "load") != LUA_TFUNCTION) {
        throw std::invalid_argument("The asset type \"" + name + "\" needs the function \"load\", which returns the value of an asset made from the bytes of its file.");
    }

    loadFunction = std::make_unique<lua::Owners::Function>(L, lua_gettop(L), ownerIndex);
    lua_pop(L, 1);
    const int reload = lua_getfield(L, table, "reload");
    if (reload != LUA_TNIL && reload != LUA_TFUNCTION) {
        throw std::invalid_argument("The \"reload\" of the asset type \"" + name + "\" must be a function, which returns the value of an asset whose file changed.");
    }

    if (reload == LUA_TFUNCTION) {
        reloadFunction = std::make_unique<lua::Owners::Function>(L, lua_gettop(L), ownerIndex);
    }
    lua_pop(L, 1);

    ending = haylen::core::ScopedConnection(scripts.onEnd([this] { release(); }));
}

std::vector<std::string> ScriptedType::readNames(lua_State* L, int table, const char* field) const {
    const int kind = lua_getfield(L, table, field);
    if (kind != LUA_TNIL && kind != LUA_TTABLE) {
        throw std::invalid_argument("The \"" + std::string(field) + "\" of the asset type \"" + name + "\" must be a list of names.");
    }

    std::vector<std::string> names;
    if (kind == LUA_TTABLE) {
        names = lua::Stack::read<std::vector<std::string>>(L, -1);
    }

    lua_pop(L, 1);
    return names;
}

// Options reach the functions as the scripts gave them, so equal tables share one asset. A type without `reload` leaves the cache when its file changes, and its live assets announce that they are stale.
ScriptedType::Description ScriptedType::describe() {
    const std::shared_ptr<ScriptedType> self = shared_from_this();
    // clang-format off
    Description description{
        .name = name,
        .extensions = extensions,
        .options = options,
        .normalize = [](const haylen::core::Json& given) { return given; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::move(request.bytes); },
        .finalize = [self](std::vector<std::uint8_t> bytes, const haylen::assets::Manager::Request& request) { return self->create(bytes, request); },
    };
    if (reloadFunction) {
        description.reload = [self](const std::shared_ptr<ScriptedAsset>& asset, haylen::assets::Manager::Request& request) { self->update(*asset, request); };
    }
    // clang-format on
    return description;
}

std::shared_ptr<ScriptedAsset> ScriptedType::create(const std::vector<std::uint8_t>& bytes, const haylen::assets::Manager::Request& request) {
    requireFunction(loadFunction, "load", request.path);
    lua_State* L = main;
    const lua::StackScope scope(L);
    pushFunction(L, *loadFunction, "load", request.path);
    Reference value = call(L, 0, bytes, request, "load");

    auto asset = std::make_shared<ScriptedAsset>(shared_from_this(), request.path, std::move(value));
    std::erase_if(assets, [](const std::weak_ptr<ScriptedAsset>& made) { return made.expired(); });
    assets.push_back(asset);
    return asset;
}

void ScriptedType::update(ScriptedAsset& asset, const haylen::assets::Manager::Request& request) {
    requireFunction(reloadFunction, "reload", request.path);
    lua_State* L = main;
    const lua::StackScope scope(L);
    pushFunction(L, *reloadFunction, "reload", request.path);
    asset.pushValue(L);
    asset.setValue(call(L, 1, request.bytes, request, "reload"));
}

// The functions go once the scripts end, so the state that the type keeps is not touched after it closed.
void ScriptedType::requireFunction(const std::unique_ptr<lua::Owners::Function>& function, std::string_view functionName, const std::string& path) const {
    if (!function) {
        throw std::runtime_error("The scripts of the app ended before the function \"" + std::string(functionName) + "\" of the asset type \"" + name + "\" made \"" + path + "\".");
    }
}

void ScriptedType::pushFunction(lua_State* L, const lua::Owners::Function& function, std::string_view functionName, const std::string& path) const {
    if (!function.push(L)) {
        throw std::runtime_error("The owner of the asset type \"" + name + "\" ended before its function \"" + std::string(functionName) + "\" made \"" + path + "\".");
    }
}

Reference ScriptedType::call(lua_State* L, int arguments, const std::vector<std::uint8_t>& bytes, const haylen::assets::Manager::Request& request, std::string_view functionName) const {
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    lua_pushlstring(L, request.path.data(), request.path.size());
    lua::JsonConverter::push(L, request.options);
    lua::Runtime::protectedCall(L, arguments + 3, 1);
    if (lua_isnil(L, -1)) {
        throw std::runtime_error("The function \"" + std::string(functionName) + "\" of the asset type \"" + name + "\" returned nothing for \"" + request.path + "\". Return the value of the asset.");
    }

    return Reference(L, -1);
}

void ScriptedType::release() noexcept {
    loadFunction.reset();
    reloadFunction.reset();
    for (const std::weak_ptr<ScriptedAsset>& made : assets) {
        if (const std::shared_ptr<ScriptedAsset> asset = made.lock()) {
            asset->release();
        }
    }
    assets.clear();
}

} // namespace haylen::lua::assets
