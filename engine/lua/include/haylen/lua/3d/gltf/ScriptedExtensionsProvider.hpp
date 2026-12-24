// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `832542889b1cb52896d2d4d24b2ce197d32cd64081e797c9f4d5f96262eea0ea`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/3d/gltf/ExtensionReaderClient.hpp"
#include "haylen/3d/gltf/ExtensionsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::gltf {

// The provider of the service `haylen.gltf.Extensions` that a Lua table gives, calling the method of the table with the name of each function. The extensions of glTF that plugins and the app read themselves, besides those that the engine knows. A file that requires one of them reads instead of failing, through `haylen.gltf`, as the mesh of an emitter of particles and as a model from bytes in memory.
class ScriptedExtensionsProvider final : public haylen::gltf::ExtensionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedExtensionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.gltf.Extensions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::gltf::ExtensionReaderClient reader, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, reader.getObject(), "haylen.gltf.ExtensionReader", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle extension) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, extension);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::gltf
