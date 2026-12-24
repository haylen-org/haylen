// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a668935dc664543907244221022c54e8931a5822bfcc118f05969003c0994a87`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/input/GlyphSetsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/input/ScriptedGlyphSetProvider.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.GlyphSets` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sets of glyphs that plugins and the app add. A prompt asks the sets for the glyph of a control from the set added last to the first, and the first set that has one answers.
class GlyphSetsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.GlyphSets";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"findGlyph", &findGlyph},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GlyphSetsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto set = readInputGlyphSetObject(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(set, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GlyphSetsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto set = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(set);
            return 0;
        });
        // clang-format on
    }

    static int findGlyph(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GlyphSetsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto binding = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto gamepad = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.findGlyph(binding, gamepad);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::GlyphSetClient readInputGlyphSetObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.input.GlyphSet", object)) {
            return haylen::input::GlyphSetClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::input::ScriptedGlyphSetProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.input.GlyphSet", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::input::GlyphSetClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.input.GlyphSet");
        return haylen::input::GlyphSetClient();
    }
};

} // namespace haylen::lua::input
