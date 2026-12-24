// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `438f4af307264e12f0efed0f6d92ecf9e44c7be9381a327b5e9ae397a2a3caac`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedPresentationStyleProvider.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"
#include "haylen/ui/PresentationStylesClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.PresentationStyles` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The styles that presentations name, the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A presentation keeps the style it was presented with and leaves at once if that style leaves before it.
class PresentationStylesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.PresentationStyles";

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
            const haylen::ui::PresentationStylesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto style = readUiPresentationStyleObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, style, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PresentationStylesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto style = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(style);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::PresentationStyleClient readUiPresentationStyleObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.PresentationStyle", object)) {
            return haylen::ui::PresentationStyleClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedPresentationStyleProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.PresentationStyle", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::PresentationStyleClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.PresentationStyle");
        return haylen::ui::PresentationStyleClient();
    }
};

} // namespace haylen::lua::ui
