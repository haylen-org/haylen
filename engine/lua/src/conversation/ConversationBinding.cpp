#include "conversation/ConversationBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/Extensions.hpp"
#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/conversation/FunctionsClient.hpp"
#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/conversation/StepTypesClient.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/conversation/ScriptedFunctionProvider.hpp"
#include "haylen/lua/conversation/ScriptedStepTypeProvider.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::conversation {

void ConversationBinding::pushConversation(lua_State* L, std::shared_ptr<haylen::conversation::Conversation> conversation) {
    lua::Userdata::emplace<haylen::conversation::Conversation>(L, std::move(conversation));
}

void ConversationBinding::pushState(lua_State* L, std::shared_ptr<haylen::conversation::ConversationState> state) {
    lua::Userdata::emplace<haylen::conversation::ConversationState>(L, std::move(state));
}

// A key of the catalog becomes its text, and anything else is the text itself, both with the variables in their placeholders.
void ConversationBinding::pushText(lua_State* L, const std::string& key, const haylen::core::Variant& arguments) {
    const haylen::localization::CatalogsClient catalogs = lua::Runtime::getEngine(L).findClient<haylen::localization::CatalogsClient>();
    if (catalogs.has(key)) {
        lua::Stack::push(L, catalogs.getText(key, arguments));
        return;
    }

    lua::Stack::push(L, haylen::localization::Catalog::format(key, arguments));
}

// Listeners run after the step that ran the commands returned, so a listener may advance the state.
void ConversationBinding::deliver(haylen::conversation::ConversationState& state) {
    state.deliverCommands();
}

// Reads a conversation with `conversation.newConversation(document)` from a table in the format of `.conversation` files.
int ConversationBinding::create(lua_State* L) {
    const haylen::core::Json document = lua::JsonConverter::read(L, 1);
    pushConversation(L, std::make_shared<haylen::conversation::Conversation>(haylen::conversation::Conversation::parse(haylen::core::JsonReader::fromTable(document, "conversation.newConversation"))));
    return 1;
}

// Starts a walk with `conversation:start(node, {variables, seed})`, whose variants repeat for the same seed.
int ConversationBinding::start(lua_State* L) {
    const std::shared_ptr<haylen::conversation::Conversation>& graph = lua::Userdata::checkShared<haylen::conversation::Conversation>(L, 1);
    const std::string node = lua::Stack::read<std::string>(L, 2);
    haylen::core::Json values = haylen::core::Json::object();
    std::uint64_t seed = std::random_device{}();
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kStartFields});
        if (lua_getfield(L, 3, "variables") != LUA_TNIL) {
            values = lua::JsonConverter::read(L, -1);
        }

        std::optional<std::int64_t> chosen;
        fields.read("seed", chosen);
        if (chosen) {
            seed = static_cast<std::uint64_t>(*chosen);
        }
    }

    auto state = std::make_shared<haylen::conversation::ConversationState>(graph, getExtensions(L), values, seed);
    state->start(node);
    pushState(L, std::move(state));
    return 1;
}

// Resumes a walk with `conversation:restore(saved)` from what `state:save()` returned.
int ConversationBinding::restore(lua_State* L) {
    const std::shared_ptr<haylen::conversation::Conversation>& graph = lua::Userdata::checkShared<haylen::conversation::Conversation>(L, 1);
    pushState(L, haylen::conversation::ConversationState::restore(graph, getExtensions(L), lua::JsonConverter::read(L, 2)));
    return 1;
}

int ConversationBinding::texts(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::conversation::Conversation>(L, 1).getTexts());
    return 1;
}

int ConversationBinding::nodes(lua_State* L) {
    const std::vector<haylen::conversation::Conversation::Node>& all = lua::Userdata::check<haylen::conversation::Conversation>(L, 1).getNodes();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua::Stack::push(L, all[index].name);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the line as `{speaker, text, key, tags}`, or nil without one.
int ConversationBinding::line(lua_State* L) {
    const haylen::conversation::ConversationState& state = lua::Userdata::check<haylen::conversation::ConversationState>(L, 1);
    if (!state.getLine()) {
        lua_pushnil(L);
        return 1;
    }

    const haylen::conversation::ConversationState::Line& shown = *state.getLine();
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, shown.speaker);
    lua_setfield(L, -2, "speaker");
    pushText(L, shown.text, state.getArguments());
    lua_setfield(L, -2, "text");
    lua::Stack::push(L, shown.text);
    lua_setfield(L, -2, "key");
    lua::Stack::push(L, shown.tags);
    lua_setfield(L, -2, "tags");
    return 1;
}

// Returns the choices that their conditions allow as `{text, key}`, empty while none waits.
int ConversationBinding::choices(lua_State* L) {
    const haylen::conversation::ConversationState& state = lua::Userdata::check<haylen::conversation::ConversationState>(L, 1);
    const std::vector<haylen::conversation::ConversationState::Choice>& offered = state.getChoices();
    const haylen::core::Variant arguments = state.getArguments();
    lua_createtable(L, static_cast<int>(offered.size()), 0);
    for (std::size_t index = 0; index < offered.size(); ++index) {
        lua_createtable(L, 0, 2);
        pushText(L, offered[index].text, arguments);
        lua_setfield(L, -2, "text");
        lua::Stack::push(L, offered[index].text);
        lua_setfield(L, -2, "key");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int ConversationBinding::finished(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).isFinished());
    return 1;
}

int ConversationBinding::variables(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).getVariables());
    return 1;
}

int ConversationBinding::node(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).getNodeName());
    return 1;
}

int ConversationBinding::advance(lua_State* L) {
    haylen::conversation::ConversationState& state = lua::Userdata::check<haylen::conversation::ConversationState>(L, 1);
    state.advance();
    deliver(state);
    return 0;
}

// Takes a choice with `state:choose(index)`, counted from 1 among `state.choices`.
int ConversationBinding::choose(lua_State* L) {
    haylen::conversation::ConversationState& state = lua::Userdata::check<haylen::conversation::ConversationState>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    if (index < 1) {
        return luaL_argerror(L, 2, "expected a choice from 1");
    }

    state.choose(static_cast<std::size_t>(index - 1));
    deliver(state);
    return 0;
}

// Asks the conditions of the choices on offer again with `state:refreshChoices()`, and returns whether the choices changed.
int ConversationBinding::refreshChoices(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).refreshChoices());
    return 1;
}

int ConversationBinding::setVariable(lua_State* L) {
    lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).setVariable(lua::Stack::read<std::string>(L, 2), lua_isnoneornil(L, 3) ? haylen::core::Json() : lua::JsonConverter::read(L, 3));
    return 0;
}

int ConversationBinding::visits(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).getVisits(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int ConversationBinding::save(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<haylen::conversation::ConversationState>(L, 1).save());
    return 1;
}

// Listens with `state:on('command', fn, {owner})`, where `fn` receives the name and the arguments of every command, and the commands that ran before the first listener reach it at once.
int ConversationBinding::on(lua_State* L) {
    const std::shared_ptr<haylen::conversation::ConversationState>& state = lua::Userdata::checkShared<haylen::conversation::ConversationState>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    if (!haylen::core::EnumNames<Event>::fromName(name)) {
        throw std::runtime_error(std::format("The conversation has no event \"{}\". Its only event is \"command\".", name));
    }

    // Without an owner the state holds the listener itself, so a listener that refers to the state never keeps it alive.
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = state->commanded.connect([function = listener.function, main](std::string_view command, const haylen::core::Json& arguments) {
        if (function->push(main)) {
            lua::Stack::push(main, command);
            lua::JsonConverter::push(main, arguments);
            lua::Runtime::protectedCall(main, 2, 0);
        }
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    deliver(*state);
    return 1;
}

const haylen::conversation::Extensions& ConversationBinding::getExtensions(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::conversation::Extensions>();
}

// Adds a function of expressions with `addFunction(name, function[, {owner}])`, which receives the values of the arguments of a call and returns its value, and returns the connection that removes it.
int ConversationBinding::addFunction(lua_State* L) {
    const auto name = lua::Stack::read<std::string_view>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kExtensionOptions});
    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, fields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    auto function = std::make_unique<ScriptedFunctionProvider>();
    function->bindTable(makeAdapter(L, 2, "call", &lua::Binding::native<&callFunction>));
    const haylen::conversation::FunctionClient object(function->getProvidedObject());

    lua::ContractValues::Storage storage;
    storage.keepProvider(std::move(function));
    storage.keepUntilEnd(L, owner);
    try {
        static_cast<void>(lua::Runtime::getEngine(L).getClient<haylen::conversation::FunctionsClient>().add(name, object, owner));
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    lua::Owners::hold(L, holder);
    return 1;
}

// Adds a kind of step with `addStepType(key, run[, {owner}])`, whose function receives the arguments of a step and the variables of the walk and returns a table of the variables it sets or nil, and returns the connection that removes it.
int ConversationBinding::addStepType(lua_State* L) {
    const auto key = lua::Stack::read<std::string_view>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kExtensionOptions});
    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, fields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    auto type = std::make_unique<ScriptedStepTypeProvider>();
    type->bindTable(makeAdapter(L, 2, "run", &lua::Binding::native<&runStep>));
    const haylen::conversation::StepTypeClient object(type->getProvidedObject());

    lua::ContractValues::Storage storage;
    storage.keepProvider(std::move(type));
    storage.keepUntilEnd(L, owner);
    try {
        static_cast<void>(lua::Runtime::getEngine(L).getClient<haylen::conversation::StepTypesClient>().add(key, object, owner));
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    lua::Owners::hold(L, holder);
    return 1;
}

// The provider calls the method of a table, so the function of the script becomes the method of a table that drops the table it is called with.
lua::Reference ConversationBinding::makeAdapter(lua_State* L, int function, const char* method, int (*adapter)(lua_State*)) {
    lua_createtable(L, 0, 1);
    lua_pushvalue(L, function);
    lua_pushcclosure(L, adapter, 1);
    lua_setfield(L, -2, method);
    lua::Reference table(L, -1);
    lua_pop(L, 1);
    return table;
}

// Calls the function of a script with the values of the list of arguments, after the table that the provider passes first.
int ConversationBinding::callFunction(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const auto count = static_cast<int>(lua_rawlen(L, 2));
    luaL_checkstack(L, count + 1, "too many arguments");
    lua_pushvalue(L, lua_upvalueindex(1));
    for (int index = 1; index <= count; ++index) {
        lua_rawgeti(L, 2, index);
    }

    lua_call(L, count, 1);
    return 1;
}

// Calls the function of a script with the arguments of the step and the variables of the walk, after the table that the provider passes first.
int ConversationBinding::runStep(lua_State* L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushvalue(L, 2);
    lua_pushvalue(L, 3);
    lua_call(L, 2, 1);
    return 1;
}

int ConversationBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newConversation", &lua::Binding::native<&create>},
        {"addFunction", &lua::Binding::native<&addFunction>},
        {"addStepType", &lua::Binding::native<&addStepType>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void ConversationBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::conversation::Conversation>(L).function("start", &lua::Binding::native<&start>).function("restore", &lua::Binding::native<&restore>).property("texts", &lua::Binding::native<&texts>).property("nodes", &lua::Binding::native<&nodes>).install();
    lua::ClassBuilder<haylen::conversation::ConversationState>(L).property("line", &lua::Binding::native<&line>).property("choices", &lua::Binding::native<&choices>).property("finished", &lua::Binding::native<&finished>).property("variables", &lua::Binding::native<&variables>).property("node", &lua::Binding::native<&node>).function("advance", &lua::Binding::native<&advance>).function("choose", &lua::Binding::native<&choose>).function("refreshChoices", &lua::Binding::native<&refreshChoices>).function("setVariable", &lua::Binding::native<&setVariable>).function("visits", &lua::Binding::native<&visits>).function("save", &lua::Binding::native<&save>).function("on", &lua::Binding::native<&on>).install();
    lua::Binding::preload(L, "haylen.conversation", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::conversation
