// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1a32ceeefa4b10fdda25e6dc88d6102041955ef13b0a0a4408e4f429a9cebf8d`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/io/MountsProvider.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::io {

// The provider of the service `haylen.io.Mounts` that a Lua table gives, calling the method of the table with the name of each function. The packages that plugins mount over the package of the app, such as a mod or the content that a user made, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read.
class ScriptedMounts final : public haylen::io::MountsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMounts() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.io.Mounts";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::io::PackageClient package, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, package.getObject(), "haylen.io.Package", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle mount) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, mount);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::io
