// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e2a91a3f9465a5ce0962c069611e3fab5e68ea8f43a33cddac04f61180688b94`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/3d/graphics/ScriptedBehaviorCall3DProvider.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The client of the interface `haylen.graphics3d.BehaviorOperation3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. An operation of the nodes of behavior graphs that a glTF extension defines, such as one that spawns an enemy. The engine asks it once for each node of a graph that names it, and every copy of the model that runs the graph shares the answer, so what a node remembers lives in the numbers that the graph keeps for it.
class BehaviorOperation3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.BehaviorOperation3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"create", &create},
            {"evaluate", &evaluate},
            {"activate", &activate},
            {"destroy", &destroy},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorOperation3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto sockets = haylen::lua::ContractValues::readSink(L, 2, &pushCGraphics3dBehaviorOperation3DSocket, storage);
            const auto options = readGraphics3dBehaviorOperation3DOptions(L, 3, storage);
            const auto result = client.create(sockets, options);
            pushGraphics3dBehaviorOperation3DNode(L, result);
            return 1;
        });
        // clang-format on
    }

    static int evaluate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorOperation3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto call = readGraphics3dBehaviorCall3DObject(L, 3, storage);
            client.evaluate(node, call);
            return 0;
        });
        // clang-format on
    }

    static int activate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorOperation3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto call = readGraphics3dBehaviorCall3DObject(L, 3, storage);
            const auto activation = readGraphics3dBehaviorOperation3DActivation(L, 4);
            client.activate(node, call, activation);
            return 0;
        });
        // clang-format on
    }

    static int destroy(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorOperation3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.destroy(node);
            return 0;
        });
        // clang-format on
    }

    static void pushCGraphics3dBehaviorOperation3DSocket(lua_State* L, const void* value) {
        pushGraphics3dBehaviorOperation3DSocket(L, haylen::core::ContractStruct::read<haylen::graphics3d::BehaviorOperation3DClient::Socket>(value));
    }

    static void pushGraphics3dBehaviorOperation3DNode(lua_State* L, const haylen::graphics3d::BehaviorOperation3DClient::Node& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.trigger);
        lua_setfield(L, -2, "trigger");
        haylen::lua::Stack::push(L, value.stateCount);
        lua_setfield(L, -2, "stateCount");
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

    [[nodiscard]] static haylen::graphics3d::BehaviorCall3DClient readGraphics3dBehaviorCall3DObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.graphics3d.BehaviorCall3D", object)) {
            return haylen::graphics3d::BehaviorCall3DClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::graphics3d::ScriptedBehaviorCall3DProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.graphics3d.BehaviorCall3D", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::graphics3d::BehaviorCall3DClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.graphics3d.BehaviorCall3D");
        return haylen::graphics3d::BehaviorCall3DClient();
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorOperation3DClient::Activation readGraphics3dBehaviorOperation3DActivation(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorOperation3DClient::Activation result;
        haylen::lua::ContractValues::readField(L, table, "entry", [&] { result.entry = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorOperation3DClient::Options readGraphics3dBehaviorOperation3DOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorOperation3DClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "configuration", [&] { result.configuration = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "inputs", [&] { result.inputs = readGraphics3dBehaviorOperation3DSocketList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorOperation3DClient::Socket readGraphics3dBehaviorOperation3DSocket(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorOperation3DClient::Socket result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::graphics3d::BehaviorOperation3DClient::SocketKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<haylen::graphics3d::BehaviorCall3DClient::ValueType>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenGraphics3DBehaviorOperation3DSocket> readGraphics3dBehaviorOperation3DSocketList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenGraphics3DBehaviorOperation3DSocket> items = storage.makeItems<HaylenGraphics3DBehaviorOperation3DSocket>(count);
        const std::span<haylen::graphics3d::BehaviorOperation3DClient::Socket> values = storage.makeItems<haylen::graphics3d::BehaviorOperation3DClient::Socket>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readGraphics3dBehaviorOperation3DSocket(L, -1, storage); });
            items[position] = haylen::graphics3d::BehaviorOperation3DClient::Socket::toC(values[position]);
        }
        return items;
    }
};

} // namespace haylen::lua::graphics3d
