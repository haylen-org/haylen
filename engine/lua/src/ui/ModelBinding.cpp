#include "ui/ModelBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::ui {

void ModelBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::ui::Model>(L).function("on", &lua::Binding::native<&on>).named(&lua::Binding::native<&get>, &lua::Binding::native<&set>).install();
}

int ModelBinding::create(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    haylen::core::Json fields = lua::JsonConverter::read(L, 1);
    for (const auto& [field, value] : fields.items()) {
        checkField(field);
    }

    lua::Userdata::emplace<haylen::ui::Model>(L, std::make_shared<haylen::ui::Model>(std::move(fields)));
    return 1;
}

void ModelBinding::checkField(std::string_view field) {
    if (field == kListen) {
        throw std::invalid_argument("A model of the UI has no field named \"on\", which is the method that listens to its changes. Give the field another name.");
    }
}

int ModelBinding::get(lua_State* L) {
    const haylen::ui::Model& model = *lua::Userdata::checkShared<haylen::ui::Model>(L, 1);
    const haylen::core::Json* value = model.find(lua::Stack::read<std::string_view>(L, 2));
    if (value == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua::JsonConverter::push(L, *value);
    return 1;
}

// A field takes the values of JSON, so a model saves and loads as it is.
int ModelBinding::set(lua_State* L) {
    haylen::ui::Model& model = *lua::Userdata::checkShared<haylen::ui::Model>(L, 1);
    const std::string field = lua::Stack::read<std::string>(L, 2);
    checkField(field);
    haylen::core::Json value;
    try {
        value = lua::JsonConverter::read(L, 3);
    } catch (const std::invalid_argument&) {
        throw std::invalid_argument("The field \"" + field + "\" of a model of the UI takes a boolean, a number, a string or a table of them, not a " + luaL_typename(L, 3) + ".");
    }

    model.set(field, std::move(value));
    return 0;
}

// Listens with `on('change', listener, {owner})`, called at the end of the frame with `{field, value}` for every change of a field, whether the app or a bound node made it. Without an owner, the listener takes the default owner or the model itself, which a GUI bound to it holds.
int ModelBinding::on(lua_State* L) {
    haylen::ui::Model& model = *lua::Userdata::checkShared<haylen::ui::Model>(L, 1);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    if (!haylen::core::EnumNames<Event>::fromName(name)) {
        throw std::invalid_argument("A model of the UI has no event \"" + std::string(name) + "\". Its only event is \"change\".");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::FrameQueue& queue = lua::Runtime::getEngine(L).getFrameQueue();
    auto slot = [function = listener.function, main](const std::string& field, const haylen::core::Json& value) { callListener(main, *function, field, value); };
    haylen::core::Connection connection = model.changed.connect(std::move(slot), {.owner = listener.lifetime, .queue = &queue});
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// A failure of the listener reaches the error screen instead of escaping into the frame queue that delivers the change.
void ModelBinding::callListener(lua_State* L, const lua::Owners::Function& listener, const std::string& field, const haylen::core::Json& value) {
    // clang-format off
    lua::Runtime::runReporting(L, [&] {
        const lua::StackScope scope(L);
        if (!listener.push(L)) {
            return;
        }

        lua_createtable(L, 0, 2);
        lua::Stack::push(L, field);
        lua_setfield(L, -2, "field");
        lua::JsonConverter::push(L, value);
        lua_setfield(L, -2, "value");
        lua::Runtime::protectedCall(L, 1, 0);
    });
    // clang-format on
}

} // namespace haylen::lua::ui
