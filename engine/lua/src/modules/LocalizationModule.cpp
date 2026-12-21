#include "modules/LocalizationModule.hpp"

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/localization/LanguageFile.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "localization/LocalizationBinding.hpp"

namespace haylen::lua::modules {

void LocalizationModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::localization::LocalizationBinding::install(L);

    // A language file reaches Lua as a table of its language and its texts.
    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::localization::LanguageFile>>("catalog", [](lua_State* state, const std::shared_ptr<haylen::localization::LanguageFile>& file) {
        lua_createtable(state, 0, 2);
        lua::Stack::push(state, file->language);
        lua_setfield(state, -2, "language");
        lua::JsonConverter::push(state, file->texts);
        lua_setfield(state, -2, "texts");
    });
    // clang-format on
}

} // namespace haylen::lua::modules
