#include "ui/ScriptedPresentationStyle.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/ui/Presentation.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::ui {

ScriptedPresentationStyle::ScriptedPresentationStyle(lua_State* L, Traits value, std::shared_ptr<lua::Owners::Function> layOutFunction, std::shared_ptr<lua::Owners::Function> adaptFunction) : state(lua::Runtime::getMainThread(L)), traits(std::move(value)), layOut(std::move(layOutFunction)), adapter(std::move(adaptFunction)) {}

// The table holds `display`, `safe`, `pointsPerUnit`, `radius`, `contentHeight`, `anchor`, `rightToLeft`, `compact`, `offset`, `top`, `highest` and `lowest`, with the options `modal`, `width`, `maxWidth`, `maxHeight` and `grabber` of the presentation.
void ScriptedPresentationStyle::pushFrame(const haylen::ui::Presentation& presentation, const Frame& frame) const {
    lua_createtable(state, 0, 17);
    lua::Stack::push(state, frame.display);
    lua_setfield(state, -2, "display");
    lua::Stack::push(state, frame.safe);
    lua_setfield(state, -2, "safe");
    lua::Stack::push(state, frame.pointsPerUnit);
    lua_setfield(state, -2, "pointsPerUnit");
    lua::Stack::push(state, frame.radius);
    lua_setfield(state, -2, "radius");
    lua::Stack::push(state, frame.contentHeight);
    lua_setfield(state, -2, "contentHeight");
    if (frame.anchor) {
        lua::Stack::push(state, *frame.anchor);
        lua_setfield(state, -2, "anchor");
    }

    lua_pushboolean(state, frame.rightToLeft ? 1 : 0);
    lua_setfield(state, -2, "rightToLeft");
    lua_pushboolean(state, frame.compact ? 1 : 0);
    lua_setfield(state, -2, "compact");
    lua::Stack::push(state, frame.offset);
    lua_setfield(state, -2, "offset");
    lua::Stack::push(state, frame.top);
    lua_setfield(state, -2, "top");
    lua::Stack::push(state, frame.highest);
    lua_setfield(state, -2, "highest");
    lua::Stack::push(state, frame.lowest);
    lua_setfield(state, -2, "lowest");

    const haylen::ui::Presentation::Options& options = presentation.getOptions();
    lua_pushboolean(state, options.modal ? 1 : 0);
    lua_setfield(state, -2, "modal");
    if (options.width) {
        lua::Stack::push(state, *options.width);
        lua_setfield(state, -2, "width");
    }

    lua::Stack::push(state, options.maxWidth);
    lua_setfield(state, -2, "maxWidth");
    lua::Stack::push(state, options.maxHeight);
    lua_setfield(state, -2, "maxHeight");
    lua_pushboolean(state, presentation.hasGrabber() ? 1 : 0);
    lua_setfield(state, -2, "grabber");
}

std::string ScriptedPresentationStyle::adapt(const haylen::ui::Presentation& presentation, const Frame& frame) const {
    const lua::StackScope scope(state);
    if (adapter == nullptr || !adapter->push(state)) {
        return {};
    }

    pushFrame(presentation, frame);
    lua::Runtime::protectedCall(state, 1, 1);
    if (lua_isnil(state, -1)) {
        return {};
    }

    if (lua_type(state, -1) != LUA_TSTRING) {
        throw std::invalid_argument("The function \"adapt\" of a presentation style returns the name of another style or nil.");
    }

    return lua::Stack::read<std::string>(state, -1);
}

// A layout reads the corners of the surface from a vector of four radii from the top left clockwise, and the drag by its name.
haylen::ui::PresentationStyle::Layout ScriptedPresentationStyle::layout(const haylen::ui::Presentation& presentation, const Frame& frame) const {
    const lua::StackScope scope(state);
    if (!layOut->push(state)) {
        return {.backdrop = false};
    }

    pushFrame(presentation, frame);
    lua::Runtime::protectedCall(state, 1, 1);
    if (!lua_istable(state, -1)) {
        throw std::invalid_argument("The function \"layout\" of a presentation style returns a table of \"area\", \"surface\" and how the presentation looks.");
    }

    Layout result;
    haylen::math::Vec4 radii{};
    const lua::Options fields(state, -1, {kLayoutFields});
    fields.read("area", result.area);
    fields.read("surface", result.surface);
    fields.read("radii", radii);
    fields.read("grabber", result.grabber);
    fields.read("arrow", result.arrow);
    fields.read("arrowUp", result.arrowUp);
    fields.read("behindScale", result.behindScale);
    fields.read("backdrop", result.backdrop);
    fields.read("shadow", result.shadow);
    fields.read("background", result.background);
    fields.read("drag", result.drag);
    result.radii = {radii.x, radii.y, radii.z, radii.w};
    return result;
}

} // namespace haylen::lua::ui
