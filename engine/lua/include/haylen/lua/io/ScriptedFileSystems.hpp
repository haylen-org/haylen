// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d2caf67dd473a5b38675740d3b23c51585028fbbde862ac113bee77ec506a926`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/io/FileSystemsProvider.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::io {

// The provider of the service `haylen.io.FileSystems` that a Lua table gives, calling the method of the table with the name of each function. The file systems that plugins mount by scheme, each of which reads the files of the addresses of its scheme, such as a file that the person picked on Android by its `content://` address, a file of Apple platforms that a security-scoped URL opens or a file handle of the browser. An asset and every read of the files of the app take such an address in place of a path, and the engine hands the address to the file system as it is, which streams its bytes without a copy of the whole file.
class ScriptedFileSystems final : public haylen::io::FileSystemsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFileSystems() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.io.FileSystems";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view scheme, haylen::io::PackageClient fileSystem, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scheme);
            haylen::lua::ContractValues::pushObject(L, fileSystem.getObject(), "haylen.io.Package", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle fileSystem) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, fileSystem);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::io
