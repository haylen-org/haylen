#include "ui/LanguageProviderBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ui/ScriptedLanguageProviderProvider.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProvidersClient.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::ui {

// The table becomes the provider of the contract, whose methods the code editors call with the table as `self`, so the registry serves scripts, plugins of C++ and prebuilt plugins alike. The capabilities name the services whose methods the table holds.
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
        throw std::runtime_error("A language provider needs the name of its language in \"language\", such as \"lua\".");
    }

    std::vector<std::uint32_t> services;
    for (std::size_t index = 0; index < kServiceMethods.size(); ++index) {
        if (hasMethod(L, 1, kServiceMethods[index])) {
            services.push_back(static_cast<std::uint32_t>(index));
        }
    }

    if (services.empty()) {
        throw std::runtime_error("A language provider needs at least one of the methods \"suggest\", \"hover\", \"signature\", \"findActions\", \"format\" and \"diagnose\".");
    }

    const haylen::ui::LanguageProviderClient::Capabilities capabilities{.services = services, .suggestionTriggers = suggestionTriggers, .signatureTriggers = signatureTriggers, .cancels = hasMethod(L, 1, "cancel")};

    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, optionFields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    auto provider = std::make_unique<ScriptedLanguageProviderProvider>();
    provider->bindTable(lua::Reference(L, 1));
    const haylen::ui::LanguageProviderClient object(provider->getProvidedObject());

    lua::ContractValues::Storage storage;
    storage.keepProvider(std::move(provider));
    storage.keepUntilEnd(L, owner);
    try {
        static_cast<void>(lua::Runtime::getEngine(L).getClient<haylen::ui::LanguageProvidersClient>().add(language, object, capabilities, owner));
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    lua::Owners::hold(L, holder);
    return 1;
}

bool LanguageProviderBinding::hasMethod(lua_State* L, int index, const char* name) {
    const int type = lua_getfield(L, index, name);
    lua_pop(L, 1);
    if (type == LUA_TNIL) {
        return false;
    }

    if (type != LUA_TFUNCTION) {
        throw std::runtime_error(std::format("The method \"{}\" of a language provider is a {}. Give a function or leave it out.", name, lua_typename(L, type)));
    }

    return true;
}

} // namespace haylen::lua::ui
