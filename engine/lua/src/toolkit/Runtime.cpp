#include "haylen/lua/Runtime.hpp"

#include <algorithm>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/ErrorReader.hpp"
#include "runtime/Jobs.hpp"
#include "runtime/Task.hpp"
#include "varn/async/AsyncModule.h"

namespace haylen::lua {

haylen::core::Engine* Runtime::findEngine(lua_State* L, const char* key) {
    lua_getfield(L, LUA_REGISTRYINDEX, key);
    auto* owner = static_cast<haylen::core::Engine*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return owner;
}

haylen::core::Engine& Runtime::getEngine(lua_State* L) {
    haylen::core::Engine* owner = findEngine(L, kEngineKey);
    if (owner != nullptr) {
        return *owner;
    }

    if (findEngine(L, kFailuresKey) != nullptr) {
        throw std::runtime_error("The app is stopping, so its scripts reach no part of the engine anymore. Let go of things before, such as in the \"stop\" of an autoload.");
    }

    throw std::runtime_error("This Lua state is not bound to a Haylen engine.");
}

lua_State* Runtime::getMainThread(lua_State* L) noexcept {
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD);
    lua_State* main = lua_tothread(L, -1);
    lua_pop(L, 1);
    return main;
}

// An exception of native code that Lua code reached may carry the position of that code in its text.
void Runtime::reportError(lua_State* L, const std::exception& exception) {
    haylen::core::Engine& engine = *findEngine(L, kFailuresKey);
    if (dynamic_cast<const haylen::core::AppError*>(&exception) != nullptr) {
        engine.reportError(exception);
        return;
    }

    engine.reportError(ErrorReader::read(exception.what()));
}

void Runtime::runChunk(lua_State* L, std::string_view source, const std::string& chunkName) {
    const int status = luaL_loadbufferx(L, source.data(), source.size(), chunkName.c_str(), "t");
    if (status != LUA_OK) {
        haylen::core::AppError error = readError(L, -1);
        lua_pop(L, 1);
        if (status == LUA_ERRSYNTAX) {
            error.setCode(haylen::core::AppError::Code::Syntax);
        }
        throw error;
    }

    protectedCall(L, 0, 0);
}

void Runtime::recordSyntaxError(lua_State* L, int index) {
    const int message = lua_absindex(L, index);
    if (lua_getfield(L, LUA_REGISTRYINDEX, kSyntaxErrorsKey) != LUA_TTABLE || luaL_len(L, -1) >= kMaxSyntaxErrors) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, kSyntaxErrorsKey);
    }
    lua_pushvalue(L, message);
    lua_rawseti(L, -2, luaL_len(L, -2) + 1);
    lua_pushvalue(L, message);
    lua_pushboolean(L, 1);
    lua_rawset(L, -3);
    lua_pop(L, 1);
}

bool Runtime::isSyntaxError(lua_State* L, int index) {
    if (lua_type(L, index) != LUA_TSTRING) {
        return false;
    }
    const int message = lua_absindex(L, index);
    if (lua_getfield(L, LUA_REGISTRYINDEX, kSyntaxErrorsKey) != LUA_TTABLE) {
        lua_pop(L, 1);
        return false;
    }
    lua_pushvalue(L, message);
    const bool recorded = lua_rawget(L, -2) == LUA_TBOOLEAN;
    lua_pop(L, 2);
    return recorded;
}

// Mirrors the stand-alone interpreter: strings and numbers are the message, values with `__tostring` describe themselves and other values name their type.
std::string Runtime::describeValue(lua_State* L, int index) {
    if (lua_isstring(L, index) != 0) {
        return lua_tostring(L, index);
    }

    if (luaL_callmeta(L, index, "__tostring") != 0) {
        std::string text = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        lua_pop(L, 1);

        if (!text.empty()) {
            return text;
        }
    }

    return std::string("(error object is a ") + luaL_typename(L, index) + " value)";
}

// The protected calls and the failure handler of Varn's tasks build their frames here, so every stack of an error reads the same.
haylen::core::AppError::Frame Runtime::makeFrame(const Level& level) {
    return {.source = std::string(level.source), .line = std::max(level.line, 0), .function = describeFunction(level), .kind = getFrameKind(level.what)};
}

haylen::core::AppError::Frame Runtime::makeSkippedFrame(int count) {
    return {.source = "...", .function = std::to_string(count) + " levels skipped", .kind = haylen::core::AppError::Frame::Kind::Native};
}

// Names the function the way Lua tracebacks do, from the calling code when it has a name, and from its kind or definition otherwise.
std::string Runtime::describeFunction(const Level& level) {
    if (!level.nameWhat.empty()) {
        return std::string(level.nameWhat) + " '" + std::string(level.name) + "'";
    }

    if (level.what == "main") {
        return "main chunk";
    }

    if (level.what != "C") {
        return "function <" + std::string(level.source) + ":" + std::to_string(level.lineDefined) + ">";
    }

    return "?";
}

haylen::core::AppError::Frame::Kind Runtime::getFrameKind(std::string_view what) noexcept {
    if (what == "C") {
        return haylen::core::AppError::Frame::Kind::Native;
    }

    return what == "main" ? haylen::core::AppError::Frame::Kind::Main : haylen::core::AppError::Frame::Kind::Script;
}

// Finds the outermost level of the stack with a binary search, since reaching a level walks every level above it.
int Runtime::findLastLevel(lua_State* L) {
    lua_Debug info{};
    int low = 1;
    int high = 1;
    while (lua_getstack(L, high, &info) != 0) {
        low = high;
        high *= 2;
    }

    while (low < high) {
        const int middle = low + (high - low) / 2;
        if (lua_getstack(L, middle, &info) != 0) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    return high - 1;
}

haylen::core::AppError Runtime::captureError(lua_State* L, const std::string& text, int level) {
    std::vector<haylen::core::AppError::Frame> frames;
    lua_Debug info{};
    const int last = findLastLevel(L);
    const bool elide = last - level > kInnerLevels + kOuterLevels;
    for (int current = level; lua_getstack(L, current, &info) != 0; ++current) {
        if (elide && current == level + kInnerLevels) {
            const int skipped = last - kOuterLevels + 1 - current;
            frames.push_back(makeSkippedFrame(skipped));
            current += skipped - 1;
            continue;
        }

        lua_getinfo(L, "Slnf", &info);
        const lua_CFunction function = lua_tocfunction(L, -1);
        lua_pop(L, 1);

        if (function == &runBody) {
            continue;
        }

        // The body of a task or a job of the engine starts its coroutine, so nothing of the app lies below it.
        if (function == &Task::body || function == &Jobs::body) {
            break;
        }

        frames.push_back(makeFrame({.source = info.short_src, .line = info.currentline, .what = info.what, .nameWhat = info.namewhat, .name = info.name != nullptr ? info.name : "", .lineDefined = info.linedefined}));
    }

    return ErrorReader::read(text, std::move(frames));
}

// An error that a kept call raised again keeps the stack of where it first rose, and the tasks of Varn forget the failure they would have taken for it.
int Runtime::handleMessage(lua_State* L) {
    // clang-format off
    return Binding::guarded(L, [L] {
        if (!takeKept(L, 1)) {
            pushCaptured(L);
            return 1;
        }

        varn::async::AsyncModule::capture(L);
        lua_pop(L, 1);
        return 1;
    });
    // clang-format on
}

void Runtime::pushCaptured(lua_State* L) {
    haylen::core::AppError error = captureError(L, describeValue(L, 1), 1);
    if (isSyntaxError(L, 1)) {
        error.setCode(haylen::core::AppError::Code::Syntax);
    }

    pushError(L, std::move(error));
}

int Runtime::keptCall(lua_State* L, int arguments, int results) {
    const int function = lua_gettop(L) - arguments;
    lua_pushcfunction(L, &keepFailure);
    lua_insert(L, function);

    const int status = lua_pcall(L, arguments, results, function);
    lua_remove(L, function);
    return status;
}

// A failure that a kept call inside this one raised again stays the failure it was, for the engine and for the tasks of Varn.
int Runtime::keepFailure(lua_State* L) {
    // clang-format off
    return Binding::guarded(L, [L] {
        lua_settop(L, 1);
        varn::async::AsyncModule::capture(L);
        if (!takeKept(L, 1)) {
            pushCaptured(L);
        }

        lua_createtable(L, 0, 3);
        lua_pushvalue(L, 1);
        lua_setfield(L, -2, "raised");
        lua_pushvalue(L, 2);
        lua_setfield(L, -2, "failure");
        lua_pushvalue(L, 3);
        lua_setfield(L, -2, "kept");
        return 1;
    });
    // clang-format on
}

// Lua calls no message handler for a memory error, which rises again as one.
int Runtime::raiseKept(lua_State* L, int status) {
    if (status != LUA_ERRRUN) {
        return lua_error(L);
    }

    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, kKeptFailureKey);
    lua_getfield(L, -1, "failure");
    return varn::async::AsyncModule::raise(L);
}

bool Runtime::takeKept(lua_State* L, int index) {
    const int value = lua_absindex(L, index);
    if (lua_getfield(L, LUA_REGISTRYINDEX, kKeptFailureKey) != LUA_TTABLE) {
        lua_pop(L, 1);
        return false;
    }

    lua_pushnil(L);
    lua_setfield(L, LUA_REGISTRYINDEX, kKeptFailureKey);

    lua_getfield(L, -1, "raised");
    const bool kept = lua_rawequal(L, -1, value) != 0;
    lua_pop(L, 1);
    if (!kept) {
        lua_pop(L, 1);
        return false;
    }

    lua_getfield(L, -1, "kept");
    lua_remove(L, -2);
    return true;
}

// The metatable comes first, so the error is never built inside a userdata that could miss its finalizer.
void Runtime::pushError(lua_State* L, haylen::core::AppError error) {
    if (Userdata::newMetatable(L, kErrorType)) {
        lua_pushcfunction(L, &collectError);
        lua_setfield(L, -2, "__gc");
        lua_pushcfunction(L, &Binding::native<&errorToString>);
        lua_setfield(L, -2, "__tostring");
    }

    void* memory = lua_newuserdatauv(L, sizeof(haylen::core::AppError), 0);
    new (memory) haylen::core::AppError(std::move(error));
    lua_insert(L, -2);
    lua_setmetatable(L, -2);
}

// Only the collector calls it, and dropping the metatable keeps an error that another finalizer brings back away from the destroyed object.
int Runtime::collectError(lua_State* L) {
    static_cast<haylen::core::AppError*>(lua_touserdata(L, 1))->~AppError();
    lua_pushnil(L);
    lua_setmetatable(L, 1);
    return 0;
}

int Runtime::errorToString(lua_State* L) {
    lua_pushstring(L, static_cast<const haylen::core::AppError*>(luaL_checkudata(L, 1, kErrorType))->what());
    return 1;
}

haylen::core::AppError Runtime::readError(lua_State* L, int index) {
    if (const auto* error = static_cast<const haylen::core::AppError*>(luaL_testudata(L, index, kErrorType))) {
        return *error;
    }

    return ErrorReader::read(describeValue(L, index));
}

void Runtime::protectedCall(lua_State* L, int arguments, int results) {
    const int function = lua_gettop(L) - arguments;
    lua_pushcfunction(L, &handleMessage);
    lua_insert(L, function);

    const int status = lua_pcall(L, arguments, results, function);
    lua_remove(L, function);

    if (status != LUA_OK) {
        haylen::core::AppError error = readError(L, -1);
        lua_pop(L, 1);
        if (status == LUA_ERRMEM) {
            error.setCode(haylen::core::AppError::Code::Memory);
        }
        throw error;
    }
}

// The body receives the empty stack it would have as a function of its own.
int Runtime::runBody(lua_State* L) {
    // clang-format off
    return Binding::guarded(L, [L] {
        const auto& call = *static_cast<const Call*>(lua_touserdata(L, 1));
        lua_settop(L, 0);
        call.invoke(call.body, L);
        return 0;
    });
    // clang-format on
}

void Runtime::runProtected(lua_State* L, Call& call) {
    lua_pushcfunction(L, &runBody);
    lua_pushlightuserdata(L, &call);
    protectedCall(L, 1, 0);
}

} // namespace haylen::lua
