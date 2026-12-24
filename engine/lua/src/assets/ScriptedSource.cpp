#include "assets/ScriptedSource.hpp"

#include <new>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::assets {

ScriptedSource::ScriptedSource(lua_State* L, int sourceIndex, int ownerIndex) : main(lua::Runtime::getMainThread(L)) {
    const int source = lua_absindex(L, sourceIndex);
    const lua::StackScope scope(L);
    if (lua_getfield(L, source, "isLocal") != LUA_TFUNCTION) {
        throw std::invalid_argument("An asset source needs the function \"isLocal\", which tells whether the file of an asset is on the device.");
    }

    isLocalFunction = std::make_shared<lua::Owners::Function>(L, lua_gettop(L), ownerIndex);
    if (lua_getfield(L, source, "acquire") != LUA_TFUNCTION) {
        throw std::invalid_argument("An asset source needs the function \"acquire\", which brings the files of the assets that are not on the device.");
    }

    acquireFunction = std::make_shared<lua::Owners::Function>(L, lua_gettop(L), ownerIndex);
}

// A source whose owner is gone no longer answers, and the manager stops asking it once the connection that the owner ends goes.
bool ScriptedSource::isLocal(std::string_view path) const {
    lua_State* L = main;
    const lua::StackScope scope(L);
    if (!isLocalFunction->push(L)) {
        return true;
    }

    lua_pushlstring(L, path.data(), path.size());
    lua::Runtime::protectedCall(L, 1, 1);
    if (!lua_isboolean(L, -1)) {
        throw std::invalid_argument("The function \"isLocal\" of an asset source must return true or false.");
    }

    return lua_toboolean(L, -1) != 0;
}

void ScriptedSource::acquire(std::vector<std::string> paths, Progress progress, Completion done) {
    lua_State* L = main;
    const lua::StackScope scope(L);
    auto request = std::make_shared<Request>(Request{.jobs = lua::Runtime::getEngine(L).getJobs(), .progress = std::move(progress), .done = std::move(done)});
    if (!acquireFunction->push(L)) {
        request->finish("The source of assets ended before it brought \"" + paths.front() + "\".");
        return;
    }

    lua_createtable(L, static_cast<int>(paths.size()), 0);
    for (std::size_t index = 0; index < paths.size(); ++index) {
        lua_pushlstring(L, paths[index].data(), paths[index].size());
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    // Both functions share the request, which fails once the script lets go of them without calling `done`.
    new (lua_newuserdatauv(L, sizeof(std::shared_ptr<Request>), 0)) std::shared_ptr<Request>(request);
    if (lua::Userdata::newMetatable(L, kRequestType)) {
        lua_pushcfunction(L, &collect);
        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);
    const int holder = lua_gettop(L);
    lua_pushvalue(L, holder);
    lua_pushcclosure(L, &lua::Binding::native<&reportProgress>, 1);
    lua_pushvalue(L, holder);
    lua_pushcclosure(L, &lua::Binding::native<&reportDone>, 1);
    lua_remove(L, holder);

    try {
        lua::Runtime::protectedCall(L, 3, 0);
    } catch (const haylen::core::AppError& failure) {
        request->finish(failure.getMessage());
    }
}

void ScriptedSource::Request::report(float share) const {
    if (done && progress) {
        jobs.postToFrame([progress = progress, share] { progress(share); });
    }
}

void ScriptedSource::Request::finish(std::string error) {
    if (!done) {
        return;
    }

    Completion answer = std::exchange(done, nullptr);
    progress = nullptr;
    jobs.postToFrame([answer = std::move(answer), error = std::move(error)] { answer(error.empty() ? haylen::core::Result<void>() : haylen::core::Result<void>(haylen::core::Failure{.message = error})); });
}

std::shared_ptr<ScriptedSource::Request>& ScriptedSource::getRequest(lua_State* L) {
    return *static_cast<std::shared_ptr<Request>*>(lua_touserdata(L, lua_upvalueindex(1)));
}

int ScriptedSource::reportProgress(lua_State* L) {
    const lua_Number share = luaL_checknumber(L, 1);
    if (share < 0.0 || share > 1.0) {
        return luaL_argerror(L, 1, "expected the share brought from 0 to 1");
    }

    // clang-format off
    return lua::Binding::guarded(L, [L, share] {
        getRequest(L)->report(static_cast<float>(share));
        return 0;
    });
    // clang-format on
}

int ScriptedSource::reportDone(lua_State* L) {
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TSTRING);
    }

    if (!getRequest(L)->done) {
        throw std::runtime_error("The function \"done\" of an asset source answers its request once.");
    }

    // clang-format off
    return lua::Binding::guarded(L, [L] {
        std::string error = lua_isnoneornil(L, 1) ? std::string() : std::string(lua_tostring(L, 1));
        getRequest(L)->finish(std::move(error));
        return 0;
    });
    // clang-format on
}

int ScriptedSource::collect(lua_State* L) {
    auto* request = static_cast<std::shared_ptr<Request>*>(lua_touserdata(L, 1));
    // clang-format off
    lua::Binding::guarded(L, [request] {
        (*request)->finish("The asset source let go of its request without calling \"done\", so the assets it was asked for did not arrive.");
        return 0;
    });
    // clang-format on
    request->~shared_ptr();
    lua_pushnil(L);
    lua_setmetatable(L, 1);
    return 0;
}

} // namespace haylen::lua::assets
