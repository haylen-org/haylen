// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b5a8035831c53b72e5dab5178e5f1c0f23c9b77b39a09c4161c96c84a344b1a5`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/SnapshotsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/core/ScriptedSnapshotPartProvider.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Snapshots` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The parts of the state of a simulation, which a network model, a replay or a tool saves at every step, takes back to a step it saved and compares between machines by the hash of each part. The engine plays no step itself: whoever runs the simulation names the steps. While it plays steps again after a restore, it marks the snapshots as resimulating, so the effects that cannot be taken back, such as sounds, do not repeat.
class SnapshotsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Snapshots";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 12> methods{{
            {"add", &add},
            {"remove", &remove},
            {"save", &save},
            {"restore", &restore},
            {"discard", &discard},
            {"getHash", &getHash},
            {"getHashes", &getHashes},
            {"setResimulating", &setResimulating},
            {"isResimulating", &isResimulating},
            {"setSimulating", &setSimulating},
            {"isSimulating", &isSimulating},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto part = readCoreSnapshotPartObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, part, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto part = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(part);
            return 0;
        });
        // clang-format on
    }

    static int save(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto step = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto result = client.save(step);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int restore(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto step = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.restore(step);
            return 0;
        });
        // clang-format on
    }

    static int discard(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto before = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.discard(before);
            return 0;
        });
        // clang-format on
    }

    static int getHash(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto step = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto result = client.getHash(step);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getHashes(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto step = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto hashes = haylen::lua::ContractValues::readSink(L, 3, &pushCCoreSnapshotsPartHash, storage);
            client.getHashes(step, hashes);
            return 0;
        });
        // clang-format on
    }

    static int setResimulating(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setResimulating(value);
            return 0;
        });
        // clang-format on
    }

    static int isResimulating(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isResimulating();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setSimulating(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setSimulating(value);
            return 0;
        });
        // clang-format on
    }

    static int isSimulating(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::SnapshotsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isSimulating();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCCoreSnapshotsPartHash(lua_State* L, const void* value) {
        pushCoreSnapshotsPartHash(L, haylen::core::ContractStruct::read<haylen::core::SnapshotsClient::PartHash>(value));
    }

    static void pushCoreSnapshotsPartHash(lua_State* L, const haylen::core::SnapshotsClient::PartHash& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.hash);
        lua_setfield(L, -2, "hash");
    }

    [[nodiscard]] static haylen::core::SnapshotPartClient readCoreSnapshotPartObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.core.SnapshotPart", object)) {
            return haylen::core::SnapshotPartClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::core::ScriptedSnapshotPartProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.core.SnapshotPart", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::core::SnapshotPartClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.core.SnapshotPart");
        return haylen::core::SnapshotPartClient();
    }
};

} // namespace haylen::lua::core
