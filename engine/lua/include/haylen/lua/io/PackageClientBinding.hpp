// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e8b32366da51d31d6ab597df96e6157817bddc1b288ebc5c22c0b3939ee0a999`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/io/PackageClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::io {

// The client of the interface `haylen.io.Package` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The files of a package, such as a package that a plugin mounts over the package of the app, which every thread lists and opens by their paths relative to the root of the package, with forward slashes, or the files of a file system that a plugin mounts by scheme, which every thread opens by their addresses, such as `content://media/external/images/12`. The engine lets the package go once with `release`, and no call reaches it after that.
class PackageClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.io.Package";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"list", &list},
            {"exists", &exists},
            {"getSize", &getSize},
            {"open", &open},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int list(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto directory = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto files = haylen::lua::ContractValues::readSink(L, 3, &pushCIoPackageFile, storage);
            client.list(directory, files);
            return 0;
        });
        // clang-format on
    }

    static int exists(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.exists(path);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getSize(path);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.open(path);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.io.PackageReader");
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }

    static void pushCIoPackageFile(lua_State* L, const void* value) {
        pushIoPackageFile(L, haylen::io::PackageClient::File::fromC(*static_cast<const HaylenIoPackageFile*>(value)));
    }

    static void pushIoPackageFile(lua_State* L, const haylen::io::PackageClient::File& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.path);
        lua_setfield(L, -2, "path");
    }
};

} // namespace haylen::lua::io
