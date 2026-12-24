// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `64df29b3e719d97305fc6c0972bc8edd6c4f6adb68443b6302807e26fa6abd00`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.SaveBackends` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The stores of the save slots outside the device that plugins add by name, which the app names when it pushes and pulls its slots.
class SaveBackendsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SaveBackends";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto backend = readStorageSaveBackendObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, backend, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto backend = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(backend);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.storage.SaveBackend");
            return 1;
        });
        // clang-format on
    }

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
