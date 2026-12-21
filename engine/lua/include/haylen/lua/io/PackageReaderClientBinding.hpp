// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4fd71c64f3d4e7c73ce18d7a6abda2aa7db14f44843486f253d379f0fb01e494`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::io {

// The client of the interface `haylen.io.PackageReader` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A file of the package, opened for reads in ranges from any thread, such as the video file that a decoder of the platform reads. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
class PackageReaderClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.io.PackageReader";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getSize", &getSize},
            {"read", &read},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageReaderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getSize();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageReaderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto offset = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto target = haylen::lua::ContractValues::readView(L, 3, storage);
            const auto result = client.read(offset, target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::io::PackageReaderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::io
