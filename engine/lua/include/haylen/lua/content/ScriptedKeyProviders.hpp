// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6f9992dbebcfe1524f220fddd0c81d7d23ba7c7ff7b27e8f9b59605eaecadbfb`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/content/KeyProvidersProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::content {

// The provider of the service `haylen.content.KeyProviders` that a Lua table gives, calling the method of the table with the name of each function. The providers of content keys that plugins of the process add, which every protected release of the process asks after the keys that the bootstrap of the release build compiles in, so a plugin of the process that starts before the first app gives the keys that open its release.
class ScriptedKeyProviders final : public haylen::content::KeyProvidersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedKeyProviders() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.content.KeyProviders";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(haylen::content::KeyProviderClient provider, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, provider.getObject(), "haylen.content.KeyProvider", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle provider) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, provider);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::content
