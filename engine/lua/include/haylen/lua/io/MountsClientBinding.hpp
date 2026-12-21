// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ffd7f8e7816dd246f534f7492dc8c0af21c9178bfe616cc23857b0f6760f049c`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/io/MountsClient.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::io {

// The client of the service `haylen.io.Mounts` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The packages that plugins mount over the package of the app, such as a mod or the content that a user made, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read.
class MountsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.io.Mounts";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::MountsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto package = readIoPackageObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, package, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::MountsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto mount = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(mount);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::io::PackageClient readIoPackageObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.io.Package", object)) {
            return haylen::io::PackageClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.io.Package", false);
        return haylen::io::PackageClient();
    }
};

} // namespace haylen::lua::io
