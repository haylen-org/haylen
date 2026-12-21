#include "platform/native/NativeBinding.hpp"

#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/native/NativeApi.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "haylen/platform/native/NativeSignature.hpp"
#include "modules/NativeModule.hpp"
#include "platform/native/NativeCallbacks.hpp"

namespace haylen::lua::platform {

int NativeBinding::available(lua_State* L) {
    lua_pushboolean(L, haylen::platform::NativeLibraries::isAvailable() ? 1 : 0);
    return 1;
}

// Loads a library with `load(name or path, {init = 'symbol', global = false})` and returns the namespace of Varn's `ffi` that calls its declared functions. A library linked into the app returns `ffi.C`, where its symbols live.
int NativeBinding::load(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    std::string init;
    bool global = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kLoadOptions});
        fields.read("init", init);
        fields.read("global", global);
    }

    haylen::platform::PlatformPlugin& plugin = lua::Runtime::getEngine(L).getService<haylen::platform::PlatformPlugin>();
    haylen::platform::NativeLibraries& libraries = plugin.getNativeLibraries();
    const haylen::platform::NativeLibraries::Library library = libraries.open(name);
    if (!init.empty()) {
        void* address = libraries.findSymbol(library, init);
        if (address == nullptr) {
            throw std::runtime_error("The native library \"" + name + "\" has no function \"" + init + "\".");
        }

        const int code = reinterpret_cast<HaylenNativeInit>(address)(&plugin.getNativeApi().getTable());
        if (code != 0) {
            throw std::runtime_error("The function \"" + init + "\" of the native library \"" + name + "\" failed with code " + std::to_string(code) + ".");
        }
    }

    pushFfi(L);
    if (library.linked) {
        lua_getfield(L, -1, "C");
        return 1;
    }

    lua_getfield(L, -1, "load");
    lua::Stack::push(L, library.path);
    lua_pushboolean(L, global ? 1 : 0);
    lua_call(L, 2, 1);
    return 1;
}

// Returns the address of a symbol as a light userdata that `ffi.cast` turns into a typed pointer, or `nil`.
int NativeBinding::findSymbol(lua_State* L) {
    haylen::platform::NativeLibraries& libraries = lua::Runtime::getEngine(L).getService<haylen::platform::PlatformPlugin>().getNativeLibraries();
    void* address = libraries.findSymbol(lua::Stack::read<std::string_view>(L, 1));
    if (address == nullptr) {
        lua_pushnil(L);
    } else {
        lua_pushlightuserdata(L, address);
    }

    return 1;
}

// Creates a callback with `callback(declaration, function, {thread = 'any' or 'frame'})`. Its pointer goes to native code, and the function receives the copied arguments on the frame thread.
int NativeBinding::callback(lua_State* L) {
    haylen::platform::NativeSignature signature = haylen::platform::NativeSignature::parse(lua::Stack::read<std::string_view>(L, 1));
    luaL_checktype(L, 2, LUA_TFUNCTION);
    std::string thread = "any";
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kCallbackOptions});
        fields.read("thread", thread);
    }

    if (thread != "any" && thread != "frame") {
        throw std::invalid_argument("The thread of a native callback is \"any\" or \"frame\", not \"" + thread + "\".");
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::modules::NativeModule& plugin = engine.getService<lua::ScriptPlugin>().getModule<lua::modules::NativeModule>();
    const std::uint64_t id = plugin.getCallbacks()->add(lua::Reference(L, 2));
    haylen::platform::NativeCallback::Link link{.owner = plugin.getCallbacks(), .mailbox = engine.getPlatform().getMailbox(), .frameThread = std::this_thread::get_id(), .id = id};
    try {
        std::shared_ptr<haylen::platform::NativeCallback> made = haylen::platform::NativeCallback::create(std::move(signature), thread == "frame" ? haylen::platform::NativeCallback::Thread::Frame : haylen::platform::NativeCallback::Thread::Any, std::move(link));
        lua::Userdata::emplace<haylen::platform::NativeCallback>(L, made);
        engine.getService<haylen::platform::PlatformPlugin>().getNativeApi().retainCallback(std::move(made));
    } catch (...) {
        plugin.getCallbacks()->remove(id);
        throw;
    }

    return 1;
}

std::shared_ptr<haylen::platform::NativeCallback>& NativeBinding::getStorage(lua_State* L) {
    return *static_cast<std::shared_ptr<haylen::platform::NativeCallback>*>(luaL_checkudata(L, 1, lua::Type<haylen::platform::NativeCallback>::kName));
}

int NativeBinding::getPointer(lua_State* L) {
    lua_pushlightuserdata(L, lua::Userdata::check<haylen::platform::NativeCallback>(L, 1).getAddress());
    return 1;
}

int NativeBinding::isReleased(lua_State* L) {
    lua_pushboolean(L, getStorage(L) == nullptr ? 1 : 0);
    return 1;
}

// Releases the function pointer, which native code must no longer call. Releasing twice does nothing.
int NativeBinding::releaseCallback(lua_State* L) {
    std::shared_ptr<haylen::platform::NativeCallback>& storage = getStorage(L);
    if (storage == nullptr) {
        return 0;
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    engine.getService<lua::ScriptPlugin>().getModule<lua::modules::NativeModule>().getCallbacks()->remove(storage->getId());
    engine.getService<haylen::platform::PlatformPlugin>().getNativeApi().releaseCallback(*storage);
    storage.reset();
    return 0;
}

void NativeBinding::pushFfi(lua_State* L) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    lua_getfield(L, -1, "ffi");
    lua_remove(L, -2);
}

int NativeBinding::open(lua_State* L) {
    lua::ClassBuilder<haylen::platform::NativeCallback>(L).property("pointer", &getPointer).property("released", &isReleased).function("release", &lua::Binding::native<&releaseCallback>).install();

    const luaL_Reg functions[] = {
        {"available", &available}, {"load", &lua::Binding::native<&load>}, {"findSymbol", &lua::Binding::native<&findSymbol>}, {"callback", &lua::Binding::native<&callback>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void NativeBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.native", &open);
}

} // namespace haylen::lua::platform
