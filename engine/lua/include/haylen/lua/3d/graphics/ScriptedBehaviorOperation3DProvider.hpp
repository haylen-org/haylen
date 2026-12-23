// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0f1d53c10b5a1ae28cacbc6b6b14ef49fb7267f9c2f6cbb0ccc33e2d599a66e3`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The provider of the interface `haylen.graphics3d.BehaviorOperation3D` that a Lua table gives, calling the method of the table with the name of each function. An operation of the nodes of behavior graphs that a glTF extension defines, such as one that spawns an enemy. The engine asks it once for each node of a graph that names it, and every copy of the model that runs the graph shares the answer, so what a node remembers lives in the numbers that the graph keeps for it.
class ScriptedBehaviorOperation3DProvider final : public haylen::graphics3d::BehaviorOperation3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBehaviorOperation3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.BehaviorOperation3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::graphics3d::BehaviorOperation3DClient::Node create(HaylenSink sockets, const haylen::graphics3d::BehaviorOperation3DClient::Options& options) override {
        haylen::lua::ContractValues::Lent lent;
        haylen::graphics3d::BehaviorOperation3DClient::Node result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushSink(L, sockets, &writeGraphics3dBehaviorOperation3DSocket, lent);
            pushGraphics3dBehaviorOperation3DOptions(L, options);
            callMethod(L, 2, 1);
            result = readGraphics3dBehaviorOperation3DNode(L, -1);
        });
        // clang-format on
        return result;
    }

    void evaluate(std::uint64_t node, haylen::graphics3d::BehaviorCall3DClient call) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("evaluate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::ContractValues::pushObject(L, call.getObject(), "haylen.graphics3d.BehaviorCall3D", &lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void activate(std::uint64_t node, haylen::graphics3d::BehaviorCall3DClient call, const haylen::graphics3d::BehaviorOperation3DClient::Activation& activation) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("activate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::ContractValues::pushObject(L, call.getObject(), "haylen.graphics3d.BehaviorCall3D", &lent);
            pushGraphics3dBehaviorOperation3DActivation(L, activation);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void destroy(std::uint64_t node) noexcept override {
        try {
            // clang-format off
            runMethod("destroy", [&](lua_State* L) {
                haylen::lua::Stack::push(L, node);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void pushGraphics3dBehaviorOperation3DActivation(lua_State* L, const haylen::graphics3d::BehaviorOperation3DClient::Activation& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.entry);
        lua_setfield(L, -2, "entry");
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
    }

    static void pushGraphics3dBehaviorOperation3DOptions(lua_State* L, const haylen::graphics3d::BehaviorOperation3DClient::Options& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.configuration);
        lua_setfield(L, -2, "configuration");
        pushGraphics3dBehaviorOperation3DSocketList(L, value.inputs);
        lua_setfield(L, -2, "inputs");
    }

    static void pushGraphics3dBehaviorOperation3DSocket(lua_State* L, const haylen::graphics3d::BehaviorOperation3DClient::Socket& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
    }

    static void pushGraphics3dBehaviorOperation3DSocketList(lua_State* L, std::span<const HaylenGraphics3DBehaviorOperation3DSocket> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushGraphics3dBehaviorOperation3DSocket(L, haylen::graphics3d::BehaviorOperation3DClient::Socket::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorOperation3DClient::Node readGraphics3dBehaviorOperation3DNode(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorOperation3DClient::Node result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "trigger");
        if (!lua_isnil(L, -1)) {
            result.trigger = haylen::lua::Stack::read<haylen::graphics3d::BehaviorOperation3DClient::Trigger>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "stateCount");
        if (!lua_isnil(L, -1)) {
            result.stateCount = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorOperation3DClient::Socket readGraphics3dBehaviorOperation3DSocket(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorOperation3DClient::Socket result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::graphics3d::BehaviorOperation3DClient::SocketKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "type");
        if (!lua_isnil(L, -1)) {
            result.type = haylen::lua::Stack::read<haylen::graphics3d::BehaviorCall3DClient::ValueType>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    static void writeGraphics3dBehaviorOperation3DSocket(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::graphics3d::BehaviorOperation3DClient::Socket value = readGraphics3dBehaviorOperation3DSocket(L, index, storage);
        const HaylenGraphics3DBehaviorOperation3DSocket converted = haylen::graphics3d::BehaviorOperation3DClient::Socket::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::graphics3d
