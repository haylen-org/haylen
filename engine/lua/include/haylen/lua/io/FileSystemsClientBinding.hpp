// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `553a1136bf08ccc0725518aca4333dd7e9da3d0955a1ef06c4b46ada4b827ea2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::io {

// The client of the service `haylen.io.FileSystems` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The file systems that plugins mount by scheme, each of which reads the files of the addresses of its scheme, such as a file that the person picked on Android by its `content://` address, a file of Apple platforms that a security-scoped URL opens or a file handle of the browser. An asset and every read of the files of the app take such an address in place of a path, and the engine hands the address to the file system as it is, which streams its bytes without a copy of the whole file.
class FileSystemsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.io.FileSystems";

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
            const haylen::io::FileSystemsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto scheme = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto fileSystem = readIoPackageObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(scheme, fileSystem, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::FileSystemsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto fileSystem = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(fileSystem);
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
