// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `33006a2ffdef725e066b7d055afdf184ad194f02d07550ff2c9a33dfe646794b`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/FilePreviewsClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.FilePreviews` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The views that a `filePreview` shows a file of the package with, by the asset type of the file: the image view for textures and vector images, the sound view for sounds, the video view for videos, the model view for models, and those that apps and plugins add. The view added last for a type answers, and the one before it answers again once that one leaves.
class FilePreviewsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.FilePreviews";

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
            const haylen::ui::FilePreviewsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto view = readUiFilePreviewsView(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto result = client.add(type, view, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::FilePreviewsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto view = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(view);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::FilePreviewsClient::View readUiFilePreviewsView(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::FilePreviewsClient::View result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "property", [&] { result.property = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::ui
