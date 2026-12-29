// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `18985341179131233ab8300ca04bb17acbf1d1df327856c8362e5c2bf93ce7f7`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendsProvider.hpp"

namespace haylen::lua::storage {

// The provider of the service `haylen.storage.SaveBackends` that a Lua table gives, calling the method of the table with the name of each function. The stores of the save slots outside the device that plugins add by name, which the app names when it pushes and pulls its slots.
class ScriptedSaveBackendsProvider final : public haylen::storage::SaveBackendsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSaveBackendsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.storage.SaveBackends";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::storage::SaveBackendClient backend, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, backend.getObject(), "haylen.storage.SaveBackend", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle backend) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, backend);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::storage::SaveBackendClient find(std::string_view name) override {
        haylen::storage::SaveBackendClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readStorageSaveBackendObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::storage::SaveBackendClient readStorageSaveBackendObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.storage.SaveBackend", object)) {
            return haylen::storage::SaveBackendClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.storage.SaveBackend", "Scripts call the objects of the interface \"haylen.storage.SaveBackend\" and implement none. Scripts push and pull the slots of the app through the backends of plugins with `storage.pushSlotAsync` and `storage.pullSlotAsync`, and move slots to a server of their own with `storage.exportSlot` and `storage.importSlot`. Implement it in the engine part of the plugin.");
        return haylen::storage::SaveBackendClient();
    }
};

} // namespace haylen::lua::storage
