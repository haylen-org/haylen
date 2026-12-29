#include "platform/OutputBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/EventsBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/System.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::platform {

// Opens an output with `display.open(id, {fullscreen, width, height, title, clearColor, owner})`, where the size of a window on a desktop is in points. The output closes with its owner, which holds it, so it stays open when the script keeps no reference to it.
int OutputBinding::open(lua_State* L) {
    const auto display = lua::Stack::read<std::string_view>(L, 1);
    haylen::platform::Output::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kOptions});
    if (fields) {
        fields->read("fullscreen", options.fullscreen);
        fields->read("width", options.size.x);
        fields->read("height", options.size.y);
        fields->read("title", options.title);
        fields->read("clearColor", options.clearColor);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    options.owner = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    lua::Userdata::emplace<haylen::platform::Output>(L, lua::Runtime::getEngine(L).getOutputs().open(display, options));
    lua::Owners::hold(L, owner);
    return 1;
}

int OutputBinding::id(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::platform::Output>(L, 1).getId()));
    return 1;
}

int OutputBinding::display(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::Output>(L, 1).getDisplayId());
    return 1;
}

int OutputBinding::state(lua_State* L) {
    const haylen::platform::Output::State value = lua::Userdata::check<haylen::platform::Output>(L, 1).getState();
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Output::State>::name(value));
    return 1;
}

int OutputBinding::shown(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::Output>(L, 1).getState() == haylen::platform::Output::State::Shown);
    return 1;
}

// The ending matters once the output closed, and an output that is open has none.
int OutputBinding::ending(lua_State* L) {
    const haylen::platform::Output& output = lua::Userdata::check<haylen::platform::Output>(L, 1);
    if (output.getState() != haylen::platform::Output::State::Closed) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Output::Ending>::name(output.getEnding()));
    return 1;
}

int OutputBinding::width(lua_State* L) {
    const haylen::graphics::RenderTarget& value = lua::Userdata::check<haylen::platform::Output>(L, 1).getTarget();
    lua::Stack::push(L, value.isValid() ? value.getWidth() : 0);
    return 1;
}

int OutputBinding::height(lua_State* L) {
    const haylen::graphics::RenderTarget& value = lua::Userdata::check<haylen::platform::Output>(L, 1).getTarget();
    lua::Stack::push(L, value.isValid() ? value.getHeight() : 0);
    return 1;
}

int OutputBinding::pixelDensity(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::Output>(L, 1).getPixelDensity());
    return 1;
}

// The target is `nil` until the output first shows.
int OutputBinding::target(lua_State* L) {
    const haylen::graphics::RenderTarget& value = lua::Userdata::check<haylen::platform::Output>(L, 1).getTarget();
    if (!value.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, value);
    return 1;
}

int OutputBinding::clearColor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::Output>(L, 1).getClearColor());
    return 1;
}

int OutputBinding::setClearColor(lua_State* L) {
    lua::Userdata::check<haylen::platform::Output>(L, 1).setClearColor(lua::Stack::read<haylen::math::Color>(L, 3));
    return 0;
}

int OutputBinding::workArea(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::Output>(L, 1).getWorkArea());
    return 1;
}

// The appearance is `nil` where the display does not tell it.
int OutputBinding::appearance(lua_State* L) {
    const std::optional<haylen::platform::Theme> value = lua::Userdata::check<haylen::platform::Output>(L, 1).getAppearance();
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *value);
    return 1;
}

int OutputBinding::close(lua_State* L) {
    lua::Runtime::getEngine(L).getOutputs().close(lua::Userdata::check<haylen::platform::Output>(L, 1));
    return 0;
}

// Pushes the table of an event of an output, which holds the output itself, so a script compares it with the one that it opened.
void OutputBinding::pushEvent(lua_State* L, const std::shared_ptr<haylen::platform::Output>& output) {
    lua_createtable(L, 0, 6);
    lua::Userdata::emplace<haylen::platform::Output>(L, output);
    lua_setfield(L, -2, "output");
}

void OutputBinding::pushHidden(lua_State* L, const haylen::platform::Outputs::OutputHidden& event) {
    pushEvent(L, event.output);
}

void OutputBinding::pushClosed(lua_State* L, const haylen::platform::Outputs::OutputClosed& event) {
    pushEvent(L, event.output);
    lua::Stack::push(L, event.display);
    lua_setfield(L, -2, "display");
    lua::Stack::push(L, event.ending);
    lua_setfield(L, -2, "ending");
    if (event.reason) {
        lua::Stack::push(L, *event.reason);
        lua_setfield(L, -2, "reason");
    }
}

// The input over an output reaches listeners with the type of its event and its position in the points of the output, the button of a press, the scroll of the wheel and the touches of the fingers.
void OutputBinding::pushInput(lua_State* L, const haylen::platform::Outputs::OutputInput& event) {
    const haylen::platform::Event& input = *event.input;
    pushEvent(L, event.output);
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Event::Type>::name(input.type));
    lua_setfield(L, -2, "type");
    lua::Stack::push(L, input.position.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, input.position.y);
    lua_setfield(L, -2, "y");

    switch (input.type) {
    case haylen::platform::Event::Type::MouseDown:
    case haylen::platform::Event::Type::MouseUp:
        lua::Stack::push(L, haylen::core::EnumNames<haylen::input::MouseButton>::name(input.mouseButton));
        lua_setfield(L, -2, "button");
        break;
    case haylen::platform::Event::Type::MouseScroll:
        lua::Stack::push(L, input.scroll.x);
        lua_setfield(L, -2, "scrollX");
        lua::Stack::push(L, input.scroll.y);
        lua_setfield(L, -2, "scrollY");
        break;
    case haylen::platform::Event::Type::TouchBegan:
    case haylen::platform::Event::Type::TouchMoved:
    case haylen::platform::Event::Type::TouchEnded:
    case haylen::platform::Event::Type::TouchCancelled:
        lua_createtable(L, static_cast<int>(input.touchCount), 0);
        for (std::size_t index = 0; index < input.touchCount; ++index) {
            const haylen::platform::TouchPoint& touch = input.touches[index];
            lua_createtable(L, 0, 4);
            lua::Stack::push(L, touch.id);
            lua_setfield(L, -2, "id");
            lua::Stack::push(L, touch.position.x);
            lua_setfield(L, -2, "x");
            lua::Stack::push(L, touch.position.y);
            lua_setfield(L, -2, "y");
            lua::Stack::push(L, touch.changed);
            lua_setfield(L, -2, "changed");
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "touches");
        break;
    default:
        break;
    }
}

void OutputBinding::install(lua_State* L) {
    using haylen::platform::Outputs;
    lua::core::EventsBinding::addPayload<Outputs::OutputShown>(&pushSize<Outputs::OutputShown>);
    lua::core::EventsBinding::addPayload<Outputs::OutputResized>(&pushSize<Outputs::OutputResized>);
    lua::core::EventsBinding::addPayload<Outputs::OutputHidden>(&pushHidden);
    lua::core::EventsBinding::addPayload<Outputs::OutputClosed>(&pushClosed);
    lua::core::EventsBinding::addPayload<Outputs::OutputInput>(&pushInput);
    lua::ClassBuilder<haylen::platform::Output>(L).property("id", &lua::Binding::native<&id>).property("display", &lua::Binding::native<&display>).property("state", &lua::Binding::native<&state>).property("shown", &lua::Binding::native<&shown>).property("ending", &lua::Binding::native<&ending>).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("pixelDensity", &lua::Binding::native<&pixelDensity>).property("workArea", &lua::Binding::native<&workArea>).property("appearance", &lua::Binding::native<&appearance>).property("target", &lua::Binding::native<&target>).property("clearColor", &lua::Binding::native<&clearColor>, &lua::Binding::native<&setClearColor>).function("close", &lua::Binding::native<&close>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::platform::Output>>).install();
}

} // namespace haylen::lua::platform
