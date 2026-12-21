#include "net/MessagePackBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstring>
#include <exception>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/MessagePack.hpp"
#include "haylen/core/MessagePackWriter.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "modules/NetModule.hpp"
#include "net/MessagePackExtensions.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::net {

MessagePackExtensions& MessagePackBinding::getExtensions(haylen::core::Engine& engine) {
    return engine.getService<lua::ScriptPlugin>().getModule<lua::modules::NetModule>().getMessagePackExtensions();
}

MessagePackCodec::DecodeOptions MessagePackBinding::readDecodeOptions(lua_State* L, int index) {
    MessagePackCodec::DecodeOptions options;
    if (lua_istable(L, index)) {
        lua::Table::readField(L, index, "largeIntegers", options.largeIntegers);
    }

    return options;
}

// Encodes a Lua value with `encodeMessagePack(value)` into a string of bytes, where a `haylen.Bytes` value becomes a binary value and a value of a metatable that an extension encodes becomes that extension.
int MessagePackBinding::encodeMessagePack(lua_State* L) {
    luaL_checkany(L, 1);
    haylen::core::MessagePackWriter writer;
    MessagePackCodec::write(L, 1, getExtensions(lua::Runtime::getEngine(L)), writer);
    const std::span<const std::byte> encoded = writer.getBytes();
    lua_pushlstring(L, reinterpret_cast<const char*>(encoded.data()), encoded.size());
    return 1;
}

int MessagePackBinding::decodeMessagePack(lua_State* L) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kDecodeOptions});
    }

    const MessagePackCodec::DecodeOptions options = readDecodeOptions(L, 2);
    const std::span<const std::byte> bytes = std::as_bytes(std::span(text.data(), text.size()));
    haylen::core::MessagePack::validate(bytes);
    MessagePackCodec::push(L, bytes, getExtensions(lua::Runtime::getEngine(L)), options);
    return 1;
}

// The bytes are copied once and checked on the task pool, and the values are made once on the frame thread, where the decoders of the extensions run, so every coroutine that awaits the promise receives the same value.
int MessagePackBinding::decodeMessagePackAsync(lua_State* L) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kDecodeOptions, lua::Promise::kTieOptions});
    }

    const MessagePackCodec::DecodeOptions options = readDecodeOptions(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua_State* main = lua::Runtime::getMainThread(L);
    const lua::Promise promise(engine);
    auto bytes = std::make_shared<std::vector<std::byte>>(text.size());
    std::memcpy(bytes->data(), text.data(), text.size());
    // clang-format off
    engine.getJobs().run([bytes] {
        haylen::core::MessagePack::validate(*bytes);
        return true;
    }, [&engine, main, promise, bytes, options](haylen::core::JobSystem::Result<bool> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result.error));
            return;
        }

        if (promise.isSettled()) {
            return;
        }

        auto held = std::make_shared<lua::Reference>();
        try {
            lua::Runtime::protectedRun(main, [&engine, &bytes, &options, &held](lua_State* state) {
                MessagePackCodec::push(state, *bytes, getExtensions(engine), options);
                *held = lua::Reference(state, -1);
                lua_pop(state, 1);
            });
        } catch (const std::exception& exception) {
            promise.reject(exception.what());
            return;
        }

        promise.resolveWith([held](lua_State* state) { held->push(state); });
    });
    // clang-format on
    promise.tie(L, 2, "net.decodeMessagePackAsync");
    promise.push(L);
    return 1;
}

// Adds an extension with `addMessagePackExtension(type, {decode, encode, metatable, owner})` and returns its `Connection`, where `decode(bytes, type)` returns the value of the bytes of the type and `encode(value)` returns the bytes of a value whose metatable is `metatable`.
int MessagePackBinding::addMessagePackExtension(lua_State* L) {
    const lua_Integer type = luaL_checkinteger(L, 1);
    if (type < -128 || type > 127) {
        throw std::invalid_argument("The type of a MessagePack extension is an integer from -128 to 127.");
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kExtensionOptions});
    const int decode = lua_getfield(L, 2, "decode") != LUA_TNIL ? lua_gettop(L) : 0;
    if (decode != 0) {
        lua::Table::requireType(L, "decode", LUA_TFUNCTION);
    }

    const int encode = lua_getfield(L, 2, "encode") != LUA_TNIL ? lua_gettop(L) : 0;
    if (encode != 0) {
        lua::Table::requireType(L, "encode", LUA_TFUNCTION);
    }

    const int metatable = lua_getfield(L, 2, "metatable") != LUA_TNIL ? lua_gettop(L) : 0;
    if (metatable != 0) {
        lua::Table::requireType(L, "metatable", LUA_TTABLE);
    }

    if ((encode == 0) != (metatable == 0)) {
        throw std::invalid_argument("A MessagePack extension that encodes takes the \"encode\" function with the \"metatable\" of the values it encodes.");
    }

    if (decode == 0 && encode == 0) {
        throw std::invalid_argument("A MessagePack extension takes a \"decode\" function, an \"encode\" function with its \"metatable\", or both.");
    }

    int owner = 0;
    if (lua_getfield(L, 2, "owner") != LUA_TNIL) {
        lua::Owners::checkOwner(L, -1);
        owner = lua_gettop(L);
    } else {
        lua_pop(L, 1);
        owner = lua::Owners::pushDefault(L);
    }

    lua::Owners::Listener listener{.owner = owner};
    if (owner != 0) {
        listener.lifetime = lua::Owners::getLifetime(L, owner);
    }

    MessagePackExtensions::Functions functions{.metatable = metatable};
    if (decode != 0) {
        functions.decode = std::make_shared<lua::Owners::Function>(L, decode, owner);
    }

    if (encode != 0) {
        functions.encode = std::make_shared<lua::Owners::Function>(L, encode, owner);
    }

    haylen::core::Connection connection = getExtensions(lua::Runtime::getEngine(L)).add(L, static_cast<std::int8_t>(type), std::move(functions));
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

void MessagePackBinding::addFunctions(lua_State* L) {
    const luaL_Reg functions[] = {
        {"encodeMessagePack", &lua::Binding::native<&encodeMessagePack>}, {"decodeMessagePack", &lua::Binding::native<&decodeMessagePack>}, {"decodeMessagePackAsync", &lua::Binding::native<&decodeMessagePackAsync>}, {"addMessagePackExtension", &lua::Binding::native<&addMessagePackExtension>}, {nullptr, nullptr},
    };
    luaL_setfuncs(L, functions, 0);
}

} // namespace haylen::lua::net
