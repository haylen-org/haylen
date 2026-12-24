// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f92f9ea44b03a3a35e738bd75386000e87561fe320252100983c1c96cffc65ed`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SystemVideoDecodersClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.SystemVideoDecoders` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The decoders of video files of the platform, such as AVFoundation on Apple platforms, the media codecs of Android and Media Foundation on Windows, which open every video file that no decoder of `haylen.graphics.VideoDecoders` recognizes.
class SystemVideoDecodersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.SystemVideoDecoders";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"open", &open},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemVideoDecodersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto file = readIoPackageReaderObject(L, 2);
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.platform.SystemVideoDecoders\", which took it in \"open\"");
            const auto result = client.open(file, path);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.VideoReader");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::io::PackageReaderClient readIoPackageReaderObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.io.PackageReader", object)) {
            return haylen::io::PackageReaderClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.io.PackageReader", "The interface \"haylen.io.PackageReader\" stays out of Lua. A reader of a file reads its ranges from any thread, where Lua never runs, and scripts read whole files through `haylen.assets`. Implement it in the engine part of the plugin.");
        return haylen::io::PackageReaderClient();
    }
};

} // namespace haylen::lua::platform
