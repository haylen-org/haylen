// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3b3ac57c33574be4670e441a8f52d51ad3f19982657f2aa244f653a71536086a`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/gltf/ExtensionReaderClient.hpp"
#include "haylen/3d/gltf/ExtensionsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::gltf {

// The client of the service `haylen.gltf.Extensions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The extensions of glTF that plugins and the app read themselves, besides those that the engine knows. A file that requires one of them reads instead of failing, through `haylen.gltf`, as the mesh of an emitter of particles and as a model from bytes in memory.
class ExtensionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.gltf.Extensions";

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
            const haylen::gltf::ExtensionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto reader = lua_isnoneornil(L, 3) ? haylen::gltf::ExtensionReaderClient() : readGltfExtensionReaderObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, reader, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::gltf::ExtensionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto extension = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(extension);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::gltf::ExtensionReaderClient readGltfExtensionReaderObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.gltf.ExtensionReader", object)) {
            return haylen::gltf::ExtensionReaderClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.gltf.ExtensionReader", "The interface \"haylen.gltf.ExtensionReader\" stays out of Lua. A reader runs on the threads of the workers that read a file, where Lua never runs, and a script adds a reader of its own with `gltf.addExtension`, which runs on the frame thread. Implement it in the engine part of the plugin.");
        return haylen::gltf::ExtensionReaderClient();
    }
};

} // namespace haylen::lua::gltf
