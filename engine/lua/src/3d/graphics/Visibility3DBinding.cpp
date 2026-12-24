#include "3d/graphics/Visibility3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Visibility3D;

int Visibility3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<Visibility3D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

int Visibility3DBinding::getComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<Visibility3D>(L, 1).getComponent());
    return 1;
}

int Visibility3DBinding::on(lua_State* L) {
    const Visibility3D& visibility = lua::Userdata::check<Visibility3D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const std::optional<Visibility3D::Event> event = haylen::core::EnumNames<Visibility3D::Event>::fromName(name);
    if (!event) {
        throw std::invalid_argument("The visibility of a node has no event \"" + name + "\". Listen to \"enter\" or \"exit\".");
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, function = listener.function] {
        lua::Runtime::runReporting(main, [main, &function] {
            lua::Runtime::protectedRun(main, [&function](lua_State* state) {
                if (function->push(state)) {
                    lua_call(state, 0, 0);
                }
            });
        });
    };
    // clang-format on
    const haylen::core::Signal<>::Options options{.owner = listener.lifetime};
    lua::Owners::pushConnection(L, listener, event == Visibility3D::Event::Enter ? visibility.onEnter(std::move(slot), options) : visibility.onExit(std::move(slot), options));
    return 1;
}

void Visibility3DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "visibility3d", &lua::Binding::native<&create>);
    // clang-format off
    lua::ClassBuilder<Visibility3D>(L)
        .property("component", &lua::Binding::native<&getComponent>)
        .property("onScreen", &lua::Binding::method<&Visibility3D::isOnScreen>)
        .function("on", &lua::Binding::native<&on>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
