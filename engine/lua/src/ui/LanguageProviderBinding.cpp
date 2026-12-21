#include "ui/LanguageProviderBinding.hpp"

#include <lua.hpp>

#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/LanguageProviders.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/Owners.hpp"
#include "ui/ScriptedLanguageProvider.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

// A provider offers the services whose functions it gives, and the triggers are strings whose every character asks for the suggestions or the signature when the person types it.
int LanguageProviderBinding::add(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options optionFields(L, 1, {kFields});
    std::string language;
    std::string suggestionTriggers;
    std::string signatureTriggers;
    optionFields.read("language", language);
    optionFields.read("suggestionTriggers", suggestionTriggers);
    optionFields.read("signatureTriggers", signatureTriggers);
    if (language.empty()) {
        return luaL_error(L, "A language provider needs the name of its language in \"language\", such as \"lua\".");
    }

    const int owner = lua::Owners::pushOwner(L, optionFields);
    ScriptedLanguageProvider::Functions functions;
    bool offered = false;
    for (std::size_t index = 0; index < kServiceFields.size(); ++index) {
        functions[index] = lua::Owners::readFunction(L, 1, kServiceFields[index], owner);
        offered = offered || functions[index] != nullptr;
    }

    if (!offered) {
        return luaL_error(L, "A language provider needs at least one of the functions \"suggest\", \"hover\", \"signature\", \"actions\", \"format\" and \"diagnose\".");
    }

    const haylen::ui::LanguageProvider::Triggers triggers{.suggestions = core::Utf8::decode(suggestionTriggers), .signature = core::Utf8::decode(signatureTriggers)};
    auto provider = std::make_shared<ScriptedLanguageProvider>(L, language, std::move(functions), lua::Owners::readFunction(L, 1, "cancel", owner), triggers, owner);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    haylen::core::Connection connection = UiBinding::getUi(L).getLanguageProviders().add(std::move(language), std::move(provider), lifetime);
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    return 1;
}

} // namespace haylen::lua::ui
