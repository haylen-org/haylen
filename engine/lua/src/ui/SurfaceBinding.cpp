#include "ui/SurfaceBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>

#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "platform/OutputBinding.hpp"
#include "runtime/Owners.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

// Makes a surface with `ui.newSurface({width, height[, scale, safeInsets, clearColor, decorative, owner]})` for a render target of that many pixels, or `ui.newSurface({output[, clearColor, decorative, owner]})` for an output that `display.open` opened. The surface ends with its owner, or with the default owner without one.
int SurfaceBinding::create(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kOptions});
    if (!fields) {
        throw std::runtime_error("Give \"ui.newSurface\" a \"width\" and a \"height\" in pixels, or an \"output\".");
    }

    std::shared_ptr<haylen::platform::Output> shown;
    if (fields->push("output")) {
        shown = lua::Userdata::checkShared<haylen::platform::Output>(L, -1);
        lua_pop(L, 1);
    }

    haylen::ui::Surface::Options options;
    if (shown) {
        const bool shaped = fields->push("width") || fields->push("height") || fields->push("scale") || fields->push("safeInsets");
        if (shaped) {
            throw std::runtime_error("A surface of an output takes its size, scale and safe area from the output, so leave out \"width\", \"height\", \"scale\" and \"safeInsets\".");
        }
    } else {
        readShape(*fields, options);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    haylen::ui::Ui& ui = UiBinding::getUi(L);
    std::shared_ptr<haylen::ui::Surface> surface = shown ? ui.createSurface(shown, lifetime) : ui.createSurface(options, lifetime);
    if (fields->push("clearColor")) {
        surface->setClearColor(lua::Stack::read<haylen::math::Color>(L, -1));
        lua_pop(L, 1);
    }

    bool decorative = false;
    fields->read("decorative", decorative);
    surface->setDecorative(decorative);
    lua::Userdata::emplace<haylen::ui::Surface>(L, std::move(surface));
    return 1;
}

void SurfaceBinding::readShape(const lua::Options& fields, haylen::ui::Surface::Options& options) {
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("scale", options.scale);
    fields.read("safeInsets", options.safeInsets);
}

std::shared_ptr<haylen::ui::Surface> SurfaceBinding::toSurface(lua_State* L, int index) {
    if (lua_isnil(L, index)) {
        return nullptr;
    }

    if (lua::Userdata::test<haylen::ui::Surface>(L, index) == nullptr) {
        throw std::runtime_error("The \"surface\" option must be a surface that \"ui.newSurface\" made.");
    }

    return lua::Userdata::checkShared<haylen::ui::Surface>(L, index);
}

int SurfaceBinding::width(lua_State* L) {
    lua::Stack::push(L, static_cast<int>(lua::Userdata::check<haylen::ui::Surface>(L, 1).getPixelSize().x));
    return 1;
}

int SurfaceBinding::height(lua_State* L) {
    lua::Stack::push(L, static_cast<int>(lua::Userdata::check<haylen::ui::Surface>(L, 1).getPixelSize().y));
    return 1;
}

int SurfaceBinding::scale(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Surface>(L, 1).getScale());
    return 1;
}

int SurfaceBinding::safeArea(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Surface>(L, 1).getSafeRect());
    return 1;
}

// The target is `nil` while the output of a surface does not show.
int SurfaceBinding::target(lua_State* L) {
    const haylen::graphics::RenderTarget& value = lua::Userdata::check<haylen::ui::Surface>(L, 1).getTarget();
    if (!value.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, value);
    return 1;
}

int SurfaceBinding::output(lua_State* L) {
    const std::shared_ptr<haylen::platform::Output>& value = lua::Userdata::check<haylen::ui::Surface>(L, 1).getOutput();
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::platform::Output>(L, value);
    return 1;
}

int SurfaceBinding::closed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Surface>(L, 1).isClosed());
    return 1;
}

int SurfaceBinding::focused(lua_State* L) {
    const haylen::ui::Surface& surface = lua::Userdata::check<haylen::ui::Surface>(L, 1);
    lua::Stack::push(L, UiBinding::getUi(L).getFocusedSurface() == &surface);
    return 1;
}

// A surface that lets the keys go hands them back to the screen.
int SurfaceBinding::setFocused(lua_State* L) {
    const haylen::ui::Surface& surface = lua::Userdata::check<haylen::ui::Surface>(L, 1);
    haylen::ui::Ui& ui = UiBinding::getUi(L);
    if (lua::Stack::read<bool>(L, 3)) {
        ui.setFocusedSurface(&surface);
    } else if (ui.getFocusedSurface() == &surface) {
        ui.setFocusedSurface(nullptr);
    }

    return 0;
}

int SurfaceBinding::clearColor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Surface>(L, 1).getClearColor());
    return 1;
}

int SurfaceBinding::setClearColor(lua_State* L) {
    lua::Userdata::check<haylen::ui::Surface>(L, 1).setClearColor(lua::Stack::read<haylen::math::Color>(L, 3));
    return 0;
}

int SurfaceBinding::decorative(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Surface>(L, 1).isDecorative());
    return 1;
}

int SurfaceBinding::setDecorative(lua_State* L) {
    lua::Userdata::check<haylen::ui::Surface>(L, 1).setDecorative(lua::Stack::read<bool>(L, 3));
    return 0;
}

// The corners are a list of four points from the top left corner of the target clockwise, or `nil` while the target shows nowhere on the screen.
int SurfaceBinding::screenCorners(lua_State* L) {
    const std::optional<std::array<haylen::math::Vec2, 4>>& corners = lua::Userdata::check<haylen::ui::Surface>(L, 1).getScreenCorners();
    if (!corners) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 4, 0);
    for (std::size_t index = 0; index < corners->size(); ++index) {
        lua::Stack::push(L, (*corners)[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SurfaceBinding::setScreenCorners(lua_State* L) {
    haylen::ui::Surface& surface = lua::Userdata::check<haylen::ui::Surface>(L, 1);
    if (lua_isnil(L, 3)) {
        surface.setScreenCorners(std::nullopt);
        return 0;
    }

    if (!lua_istable(L, 3) || lua_rawlen(L, 3) != 4) {
        throw std::runtime_error("The \"screenCorners\" of a surface are four points, the corners of its target on the screen from the top left one clockwise, or nil.");
    }

    std::array<haylen::math::Vec2, 4> corners{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        lua_rawgeti(L, 3, static_cast<lua_Integer>(index + 1));
        corners[index] = lua::Stack::read<haylen::math::Vec2>(L, -1);
        lua_pop(L, 1);
    }

    surface.setScreenCorners(corners);
    return 0;
}

// Hands the surface a pointer with `surface:pointer(kind, x, y[, {id, device, button, scrollX, scrollY}])` at a place in its UI units, such as where a ray from the camera meets a panel that shows the surface.
int SurfaceBinding::pointer(lua_State* L) {
    haylen::ui::Surface& surface = lua::Userdata::check<haylen::ui::Surface>(L, 1);
    haylen::ui::PointerEvent event;
    event.kind = lua::Stack::read<haylen::ui::PointerEvent::Kind>(L, 2);
    event.position = {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)};
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kPointerOptions});
        fields.read("id", event.id);
        fields.read("device", event.device);
        fields.read("button", event.button);
        fields.read("scrollX", event.scroll.x);
        fields.read("scrollY", event.scroll.y);
    }

    surface.pointer(event);
    return 0;
}

// Gives a surface of a render target a new shape with `surface:reshape({width, height, scale, safeInsets})`, where a missing field keeps its value.
int SurfaceBinding::reshape(lua_State* L) {
    haylen::ui::Surface& surface = lua::Userdata::check<haylen::ui::Surface>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const math::Vec2 pixels = surface.getPixelSize();
    const math::Vec2 size = surface.getSize();
    const math::Rect2D safe = surface.getSafeRect();
    haylen::ui::Surface::Options options{
        .width = static_cast<int>(pixels.x),
        .height = static_cast<int>(pixels.y),
        .scale = surface.getScale(),
        .safeInsets = {.left = safe.x, .top = safe.y, .right = size.x - safe.getRight(), .bottom = size.y - safe.getBottom()},
        .clear = surface.getClearColor(),
    };
    const lua::Options fields(L, 2, {kShapeOptions});
    readShape(fields, options);
    surface.reshape(options);
    return 0;
}

int SurfaceBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::ui::Surface>(L, 1).close();
    return 0;
}

void SurfaceBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::ui::Surface>(L)
        .property("width", &lua::Binding::native<&width>)
        .property("height", &lua::Binding::native<&height>)
        .property("scale", &lua::Binding::native<&scale>)
        .property("safeArea", &lua::Binding::native<&safeArea>)
        .property("target", &lua::Binding::native<&target>)
        .property("output", &lua::Binding::native<&output>)
        .property("closed", &lua::Binding::native<&closed>)
        .property("focused", &lua::Binding::native<&focused>, &lua::Binding::native<&setFocused>)
        .property("clearColor", &lua::Binding::native<&clearColor>, &lua::Binding::native<&setClearColor>)
        .property("decorative", &lua::Binding::native<&decorative>, &lua::Binding::native<&setDecorative>)
        .property("screenCorners", &lua::Binding::native<&screenCorners>, &lua::Binding::native<&setScreenCorners>)
        .function("pointer", &lua::Binding::native<&pointer>)
        .function("reshape", &lua::Binding::native<&reshape>)
        .function("close", &lua::Binding::native<&close>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::ui::Surface>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::ui
