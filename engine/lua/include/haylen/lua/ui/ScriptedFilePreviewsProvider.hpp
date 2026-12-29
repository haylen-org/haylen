// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9386ca03a0be3bd11bf09825c651e00bc4468df69ff477b7950fdce5b5d4dc57`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/FilePreviewsClient.hpp"
#include "haylen/ui/FilePreviewsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.FilePreviews` that a Lua table gives, calling the method of the table with the name of each function. The views that a `filePreview` shows a file of the package with, by the asset type of the file: the image view for textures and vector images, the sound view for sounds, the video view for videos, the model view for models, and those that apps and plugins add. The view added last for a type answers, and the one before it answers again once that one leaves.
class ScriptedFilePreviewsProvider final : public haylen::ui::FilePreviewsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFilePreviewsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.FilePreviews";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view type, const haylen::ui::FilePreviewsClient::View& view, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            pushUiFilePreviewsView(L, view);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle view) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, view);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushUiFilePreviewsView(lua_State* L, const haylen::ui::FilePreviewsClient::View& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.property);
        lua_setfield(L, -2, "property");
    }
};

} // namespace haylen::lua::ui
