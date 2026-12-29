// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bc9b32ad4c19eceba5d636ab25b47994664f26c9b4b91c264f0fe0fae7fd6fe3`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/SnapshotsClient.hpp"
#include "haylen/core/SnapshotsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.Snapshots` that a Lua table gives, calling the method of the table with the name of each function. The parts of the state of a simulation, which a network model, a replay or a tool saves at every step, takes back to a step it saved and compares between machines by the hash of each part. The engine plays no step itself: whoever runs the simulation names the steps. While it plays steps again after a restore, it marks the snapshots as resimulating, so the effects that cannot be taken back, such as sounds, do not repeat.
class ScriptedSnapshotsProvider final : public haylen::core::SnapshotsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSnapshotsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.Snapshots";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "save", "restore", "discard", "getHash", "getHashes", "setResimulating", "isResimulating", "setSimulating", "isSimulating"});
    }

    HaylenHandle add(std::string_view name, haylen::core::SnapshotPartClient part, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, part.getObject(), "haylen.core.SnapshotPart", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle part) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, part);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("save", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void restore(std::uint64_t step) override {
        // clang-format off
        runMethod("restore", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void discard(std::uint64_t before) override {
        // clang-format off
        runMethod("discard", [&](lua_State* L) {
            haylen::lua::Stack::push(L, before);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t getHash(std::uint64_t step) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("getHash", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void getHashes(std::uint64_t step, HaylenSink hashes) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getHashes", [&](lua_State* L) {
            haylen::lua::Stack::push(L, step);
            haylen::lua::ContractValues::pushSink(L, hashes, &writeCoreSnapshotsPartHash, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setResimulating(bool value) override {
        // clang-format off
        runMethod("setResimulating", [&](lua_State* L) {
            haylen::lua::Stack::push(L, value);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isResimulating() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isResimulating", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setSimulating(bool value) noexcept override {
        try {
            // clang-format off
            runMethod("setSimulating", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool isSimulating() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isSimulating", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    [[nodiscard]] static haylen::core::SnapshotsClient::PartHash readCoreSnapshotsPartHash(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::SnapshotsClient::PartHash result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "hash", [&] { result.hash = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    static void writeCoreSnapshotsPartHash(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::core::SnapshotsClient::PartHash value = readCoreSnapshotsPartHash(L, index, storage);
        const HaylenCoreSnapshotsPartHash converted = haylen::core::SnapshotsClient::PartHash::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::core
