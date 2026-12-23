#include "viewport/ViewportBinding.hpp"

#include <lua.hpp>

#include <array>
#include <optional>
#include <span>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"

namespace haylen::lua::viewport {

int ViewportBinding::designSize(lua_State* L) {
    const haylen::math::Vec2 size = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getDesignSize();
    lua::Stack::push(L, size.x);
    lua::Stack::push(L, size.y);
    return 2;
}

int ViewportBinding::visibleRect(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect());
    return 1;
}

int ViewportBinding::safeRect(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getSafeRect());
    return 1;
}

// Returns the edges that native views reserve as a table of design units, which the safe rectangle already leaves out.
int ViewportBinding::reservedInsets(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::math::Insets& pixels = engine.getReservedInsets();
    const haylen::math::Vec2 scale = engine.getService<haylen::graphics::Viewport>().getPixelsPerUnit();
    lua::Stack::push(L, haylen::math::Insets{.left = pixels.left / scale.x, .top = pixels.top / scale.y, .right = pixels.right / scale.x, .bottom = pixels.bottom / scale.y});
    return 1;
}

// Returns the cutouts of the screen over the window as a list of rectangles of design units.
int ViewportBinding::cutouts(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::graphics::Viewport& viewport = engine.getService<haylen::graphics::Viewport>();
    const std::span<const haylen::math::Rect2D> cutouts = engine.getCutouts();
    lua_createtable(L, static_cast<int>(cutouts.size()), 0);
    for (std::size_t index = 0; index < cutouts.size(); ++index) {
        lua::Stack::push(L, haylen::math::Rect2D::fromMinMax(viewport.toDesign(cutouts[index].getMin()), viewport.toDesign(cutouts[index].getMax())));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

int ViewportBinding::pixelRect(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getPixelRect());
    return 1;
}

int ViewportBinding::pixelsPerUnit(lua_State* L) {
    const haylen::math::Vec2 scale = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getPixelsPerUnit();
    lua::Stack::push(L, scale.x);
    lua::Stack::push(L, scale.y);
    return 2;
}

int ViewportBinding::toDesign(lua_State* L) {
    const haylen::math::Vec2 point = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().toDesign({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)});
    lua::Stack::push(L, point.x);
    lua::Stack::push(L, point.y);
    return 2;
}

int ViewportBinding::toFramebuffer(lua_State* L) {
    const haylen::math::Vec2 point = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().toFramebuffer({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)});
    lua::Stack::push(L, point.x);
    lua::Stack::push(L, point.y);
    return 2;
}

// The scaling and the design size change through the service of the contract, which maps the viewport again at once.
haylen::viewport::ViewportClient ViewportBinding::getClient(lua_State* L) {
    static const HaylenName name = haylen::core::Names::intern(haylen::viewport::ViewportClient::kName);
    return haylen::viewport::ViewportClient(lua::Runtime::getEngine(L).findObject(name));
}

int ViewportBinding::scaling(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getScaling());
    return 1;
}

int ViewportBinding::setScaling(lua_State* L) {
    getClient(L).setScaling(lua::Stack::read<haylen::viewport::ScalingPolicy>(L, 1));
    return 0;
}

int ViewportBinding::setDesignSize(lua_State* L) {
    getClient(L).setDesignSize({lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2)});
    return 0;
}

// Returns the simulated safe area as a device name or insets from the top clockwise, or `nil` while the device reports its own.
int ViewportBinding::safeAreaSimulation(lua_State* L) {
    const std::optional<haylen::platform::SafeAreaSimulation>& simulation = lua::Runtime::getEngine(L).getSafeAreaSimulation();
    if (!simulation) {
        lua_pushnil(L);
        return 1;
    }

    lua::JsonConverter::push(L, simulation->toJson());
    return 1;
}

// Simulates the safe area of a device by name or of insets in window points with `setSafeAreaSimulation(value)`, and `nil` goes back to the safe area of the device.
int ViewportBinding::setSafeAreaSimulation(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    if (lua_isnoneornil(L, 1)) {
        engine.setSafeAreaSimulation(std::nullopt);
        return 0;
    }

    engine.setSafeAreaSimulation(haylen::platform::SafeAreaSimulation::fromJson(lua::JsonConverter::read(L, 1)));
    return 0;
}

int ViewportBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"designSize", &lua::Binding::native<&designSize>},
        {"visibleRect", &lua::Binding::native<&visibleRect>},
        {"safeRect", &lua::Binding::native<&safeRect>},
        {"reservedInsets", &lua::Binding::native<&reservedInsets>},
        {"cutouts", &lua::Binding::native<&cutouts>},
        {"pixelRect", &lua::Binding::native<&pixelRect>},
        {"pixelsPerUnit", &lua::Binding::native<&pixelsPerUnit>},
        {"toDesign", &lua::Binding::native<&toDesign>},
        {"toFramebuffer", &lua::Binding::native<&toFramebuffer>},
        {"scaling", &lua::Binding::native<&scaling>},
        {"setScaling", &lua::Binding::native<&setScaling>},
        {"setDesignSize", &lua::Binding::native<&setDesignSize>},
        {"safeAreaSimulation", &lua::Binding::native<&safeAreaSimulation>},
        {"setSafeAreaSimulation", &lua::Binding::native<&setSafeAreaSimulation>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void ViewportBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.viewport", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::viewport
