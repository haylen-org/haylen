#include "core/ScriptedEffectFactory.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>

#include "core/ScriptedTransition.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/scenes/TransitionObject.hpp"

namespace haylen::lua::core {

ScriptedEffectFactory::ScriptedEffectFactory(haylen::scenes::EffectsClient registry, std::shared_ptr<lua::Owners::Function> factory, lua_State* L) noexcept : effects(registry), function(std::move(factory)), state(L) {}

// The function receives the `direction` and the `color` of the change and returns the table of the effect, which takes the fields of a custom effect.
haylen::scenes::TransitionClient ScriptedEffectFactory::make(const haylen::scenes::ScenesClient::EffectOptions& options) {
    if (blocked || !function->push(state)) {
        return {};
    }

    lua_createtable(state, 0, 2);
    lua::Stack::push(state, options.direction);
    lua_setfield(state, -2, "direction");
    lua::Stack::push(state, options.color);
    lua_setfield(state, -2, "color");
    lua::Runtime::protectedCall(state, 1, 1);

    if (!lua_istable(state, -1)) {
        lua_pop(state, 1);
        throw std::invalid_argument("The factory of a transition effect must return the table of the effect.");
    }

    auto effect = std::make_shared<ScriptedTransition>(state, -1);
    lua_pop(state, 1);
    return haylen::scenes::TransitionObject::lend(std::move(effect), {});
}

void ScriptedEffectFactory::disconnect() {
    if (handle == 0) {
        return;
    }

    const HaylenHandle added = handle;
    handle = 0;
    effects.remove(added);
}

} // namespace haylen::lua::core
