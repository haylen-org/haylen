// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5d6fff66fefcccdef681cb279bbc43ead6ddae4886a0cca8ed1a4e6e04609e7c`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/gltf/ExtensionReader3DClient.hpp"
#include "haylen/3d/gltf/Extensions3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::gltf {

// The provider of the service `haylen.gltf.Extensions3D` that a Lua table gives, calling the method of the table with the name of each function. The extensions of glTF that plugins and the app read themselves, besides those that the engine knows. A file that requires one of them reads instead of failing, through `haylen.gltf`, as the mesh of an emitter of particles and as a model from bytes in memory.
class ScriptedExtensions3DProvider final : public haylen::gltf::Extensions3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedExtensions3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.gltf.Extensions3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::gltf::ExtensionReader3DClient reader, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, reader.getObject(), "haylen.gltf.ExtensionReader3D", &lent);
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
