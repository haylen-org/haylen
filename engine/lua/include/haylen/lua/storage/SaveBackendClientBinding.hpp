// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `69a49c1ef9df11ae273f70502b222f0e3d076d21fd2c6b5ac629694e7f492cb0`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/storage/SaveBackendClient.hpp"

namespace haylen::lua::storage {

// The client of the interface `haylen.storage.SaveBackend` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A store of the save slots of the app outside the device, such as the cloud saves of a platform or of a service, which a plugin adds to `haylen.storage.SaveBackends` and which the app pushes slots to and pulls them from. A slot travels as the bytes of its file, which hold its origin, its time and a checksum, so the backend stores them as they are. Each call answers once through its callback on the frame thread, and later than the call or within it.
class SaveBackendClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SaveBackend";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"uploadSlot", &uploadSlot},
            {"downloadSlot", &downloadSlot},
            {"removeSlot", &removeSlot},
            {"listSlots", &listSlots},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int uploadSlot(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto bytes = haylen::lua::ContractValues::readBytes(L, 3, storage);
            const auto expected = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            const auto done = haylen::lua::ContractValues::readCallback(L, 5, &pushCStorageSaveBackendDone, storage);
            storage.handCallbacks();
            client.uploadSlot(slot, bytes, expected, done);
            return 0;
        });
        // clang-format on
    }

    static int downloadSlot(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCStorageSaveBackendDownloaded, storage);
            storage.handCallbacks();
            client.downloadSlot(slot, done);
            return 0;
        });
        // clang-format on
    }

    static int removeSlot(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto slot = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCStorageSaveBackendDone, storage);
            storage.handCallbacks();
            client.removeSlot(slot, done);
            return 0;
        });
        // clang-format on
    }

    static int listSlots(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SaveBackendClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto done = haylen::lua::ContractValues::readCallback(L, 2, &pushCStorageSaveBackendListed, storage);
            storage.handCallbacks();
            client.listSlots(done);
            return 0;
        });
        // clang-format on
    }

    static void pushCStorageSaveBackendDone(lua_State* L, const void* value) {
        pushStorageSaveBackendDone(L, haylen::storage::SaveBackendClient::Done::fromC(*static_cast<const HaylenStorageSaveBackendDone*>(value)));
    }

    static void pushCStorageSaveBackendDownloaded(lua_State* L, const void* value) {
        pushStorageSaveBackendDownloaded(L, haylen::storage::SaveBackendClient::Downloaded::fromC(*static_cast<const HaylenStorageSaveBackendDownloaded*>(value)));
    }

    static void pushCStorageSaveBackendListed(lua_State* L, const void* value) {
        pushStorageSaveBackendListed(L, haylen::storage::SaveBackendClient::Listed::fromC(*static_cast<const HaylenStorageSaveBackendListed*>(value)));
    }

    static void pushStorageSaveBackendDone(lua_State* L, const haylen::storage::SaveBackendClient::Done& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageSaveBackendDownloaded(lua_State* L, const haylen::storage::SaveBackendClient::Downloaded& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::ContractValues::pushBytes(L, value.bytes);
        lua_setfield(L, -2, "bytes");
        haylen::lua::Stack::push(L, value.version);
        lua_setfield(L, -2, "version");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushStorageSaveBackendListed(lua_State* L, const haylen::storage::SaveBackendClient::Listed& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::VariantConverter::push(L, value.slots);
        lua_setfield(L, -2, "slots");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }
};

} // namespace haylen::lua::storage
