// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8649e760d7d1e945c1cdda6b8f760143faca1e73f2d6860b76b461906228ee04`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/text/ScriptedLanguageSegmenterProvider.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmentersClient.hpp"

namespace haylen::lua::text {

// The client of the service `haylen.text.LanguageSegmenters` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The language segmenters, which change what the Unicode rules of the engine find in every text that the engine lays out, in the order they were added, after the one of the engine for Thai. Text that is laid out already is laid out again once a segmenter is added or leaves.
class LanguageSegmentersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.text.LanguageSegmenters";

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
            const haylen::text::LanguageSegmentersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto segmenter = readTextLanguageSegmenterObject(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(segmenter, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::text::LanguageSegmentersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto segmenter = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(segmenter);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::text::LanguageSegmenterClient readTextLanguageSegmenterObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.text.LanguageSegmenter", object)) {
            return haylen::text::LanguageSegmenterClient(object);
        }
        if (lua_istable(L, index)) {
            if (const std::string_view missing = haylen::lua::text::ScriptedLanguageSegmenterProvider::findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.text.LanguageSegmenter", missing);
            }
            auto provider = std::make_unique<haylen::lua::text::ScriptedLanguageSegmenterProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::text::LanguageSegmenterClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.text.LanguageSegmenter");
        return haylen::text::LanguageSegmenterClient();
    }
};

} // namespace haylen::lua::text
