#include "platform/WindowBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EventsBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/FoldSimulation.hpp"
#include "haylen/platform/FullscreenTarget.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/WindowPlacement.hpp"
#include "platform/SystemAnswerBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::platform {

// A region is a rectangle when it is a `Rect2D`, has an `x` field or holds numbers, and a polygon when it holds points.
bool WindowBinding::isRect(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::math::Rect2D>(L, index) != nullptr) {
        return true;
    }

    lua_getfield(L, index, "x");
    lua_rawgeti(L, index, 1);
    const bool rect = !lua_isnil(L, -2) || lua_type(L, -1) == LUA_TNUMBER;
    lua_pop(L, 2);
    return rect;
}

haylen::math::Polygon2D::Outline WindowBinding::readRegion(lua_State* L, int index) {
    if (!lua::Userdata::test<haylen::math::Rect2D>(L, index) && !lua_istable(L, index)) {
        throw std::runtime_error(std::format("A mouse passthrough region is a rectangle or a polygon, not a {}.", luaL_typename(L, index)));
    }

    if (isRect(L, index)) {
        const haylen::math::Rect2D rect = lua::Stack::read<haylen::math::Rect2D>(L, index);
        return {rect.getMin(), {rect.getRight(), rect.y}, rect.getMax(), {rect.x, rect.getBottom()}};
    }

    const lua_Integer count = static_cast<lua_Integer>(lua_rawlen(L, index));
    if (count < 3) {
        throw std::runtime_error("A mouse passthrough polygon needs at least three points.");
    }

    haylen::math::Polygon2D::Outline outline;
    outline.reserve(static_cast<std::size_t>(count));
    for (lua_Integer point = 1; point <= count; ++point) {
        lua_rawgeti(L, index, point);
        outline.push_back(lua::Stack::read<haylen::math::Vec2>(L, -1));
        lua_pop(L, 1);
    }

    return outline;
}

haylen::math::Rect2D WindowBinding::toDesign(const haylen::graphics::Viewport& viewport, const haylen::math::Rect2D& pixels) {
    return haylen::math::Rect2D::fromMinMax(viewport.toDesign(pixels.getMin()), viewport.toDesign(pixels.getMax()));
}

void WindowBinding::pushArea(lua_State* L, const haylen::graphics::Viewport& viewport, const haylen::math::Rect2D& pixels) {
    const haylen::math::Rect2D area = toDesign(viewport, pixels);
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, area.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, area.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, area.width);
    lua_setfield(L, -2, "width");
    lua::Stack::push(L, area.height);
    lua_setfield(L, -2, "height");
}

// The fold reaches listeners in design units, like the safe area, with the posture and the segments of the window on each side of it, and the area of the fold when there is one.
void WindowBinding::pushFoldChanged(lua_State* L, const haylen::core::Engine::WindowFoldChanged& event) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::graphics::Viewport& viewport = engine.getService<haylen::graphics::Viewport>();
    const haylen::math::Vec2 size = engine.getWindow().getFramebufferSize();
    const std::optional<haylen::platform::Fold>& value = event.fold;
    const std::vector<haylen::math::Rect2D> areas = value ? value->getSegments(size) : std::vector<haylen::math::Rect2D>{{0.0F, 0.0F, size.x, size.y}};

    lua_createtable(L, 0, 3);
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Fold::Posture>::name(value ? value->getPosture() : haylen::platform::Fold::Posture::Flat));
    lua_setfield(L, -2, "posture");
    lua_createtable(L, static_cast<int>(areas.size()), 0);
    for (std::size_t index = 0; index < areas.size(); ++index) {
        pushArea(L, viewport, areas[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "segments");
    if (!value) {
        return;
    }

    pushArea(L, viewport, value->bounds);
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Fold::Axis>::name(value->axis));
    lua_setfield(L, -2, "axis");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Fold::State>::name(value->state));
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, value->separating);
    lua_setfield(L, -2, "separating");
    lua::Stack::push(L, value->occluding);
    lua_setfield(L, -2, "occluding");
    lua_setfield(L, -2, "fold");
}

void WindowBinding::pushCutoutsChanged(lua_State* L, const haylen::core::Engine::WindowCutoutsChanged& event) {
    const haylen::graphics::Viewport& viewport = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>();
    lua_createtable(L, 0, 1);
    lua_createtable(L, static_cast<int>(event.cutouts.size()), 0);
    for (std::size_t index = 0; index < event.cutouts.size(); ++index) {
        pushArea(L, viewport, event.cutouts[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "cutouts");
}

int WindowBinding::framebufferSize(lua_State* L) {
    const haylen::math::Vec2 value = lua::Runtime::getEngine(L).getWindow().getFramebufferSize();
    lua::Stack::push(L, value.x);
    lua::Stack::push(L, value.y);
    return 2;
}

int WindowBinding::attached(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isWindowAttached());
    return 1;
}

int WindowBinding::pixelDensity(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getPixelDensity());
    return 1;
}

int WindowBinding::fullscreen(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isFullscreen());
    return 1;
}

// A mode is a table with its size in pixels and an optional refresh rate, such as one of the modes of `display.list()`, whose pixel density it ignores.
haylen::platform::Display::Mode WindowBinding::readMode(lua_State* L, int index) {
    luaL_argexpected(L, lua_istable(L, index), 2, "table with the width and the height of a mode");
    const lua::Options fields(L, index, {kModeFields});
    haylen::platform::Display::Mode mode{};
    fields.read("width", mode.width);
    fields.read("height", mode.height);
    fields.read("refreshRate", mode.refreshRate);
    if (mode.width <= 0 || mode.height <= 0) {
        throw std::runtime_error("A fullscreen mode needs a positive \"width\" and \"height\" in pixels.");
    }

    return mode;
}

// Takes `setFullscreenAsync(enabled, {display, mode, owner, cancel})`, where `display` and `mode` choose the display that the window covers and a mode of it for exclusive fullscreen, and returns a promise of the answer.
int WindowBinding::setFullscreen(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::platform::Window& window = engine.getWindow();
    const bool enabled = lua::Stack::read<bool>(L, 1);
    haylen::platform::Window::Fullscreen target;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFullscreenOptions, lua::Promise::kTieOptions});
        fields.read("display", target.display);
        lua_getfield(L, 2, "mode");
        if (!lua_isnil(L, -1)) {
            target.mode = readMode(L, lua_gettop(L));
        }

        lua_pop(L, 1);
    }

    if (target.display.empty() && !target.mode) {
        return SystemAnswerBinding::ask(L, 2, "window.setFullscreenAsync", [enabled, &window](SystemAnswerBinding::Answer answer) { window.setFullscreen(enabled, std::move(answer)); });
    }

    luaL_argcheck(L, enabled, 2, "a display or a mode only goes with true");

    // A display that is not connected or a mode that it does not list raises before the call waits for an answer.
    static_cast<void>(haylen::platform::FullscreenTarget::resolve(engine.getDisplays().getAll(), engine.getDisplays().getWindowDisplay().id, target));
    return SystemAnswerBinding::ask(L, 2, "window.setFullscreenAsync", [&target, &window](SystemAnswerBinding::Answer answer) { window.enterFullscreen(target, std::move(answer)); });
}

int WindowBinding::resizable(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isResizable());
    return 1;
}

int WindowBinding::setResizable(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setResizable(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::setTitle(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setTitle(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int WindowBinding::cursor(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getCursor());
    return 1;
}

int WindowBinding::setCursor(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setCursor(lua::Stack::read<haylen::platform::Window::Cursor>(L, 1));
    return 0;
}

std::function<void(haylen::platform::SystemAnswer)> WindowBinding::logAnswer(std::string_view function) {
    // clang-format off
    return [name = std::string(function)](const haylen::platform::SystemAnswer& answer) {
        if (answer.state != haylen::platform::SystemAnswer::State::Granted) {
            haylen::core::Log::warning("The request of \"{}\" did not reach the window. {}", name, answer.message);
        }
    };
    // clang-format on
}

// Takes `addCursor(cursor, {owner})` and returns the connection that ends the request.
int WindowBinding::addCursor(lua_State* L) {
    const auto value = lua::Stack::read<haylen::platform::Window::Cursor>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addCursor(value, listener.lifetime));
    return 1;
}

// Takes `addFullscreen(enabled, {owner})` and returns the connection that ends the request.
int WindowBinding::addFullscreen(lua_State* L) {
    const bool enabled = lua::Stack::read<bool>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addFullscreen(enabled, listener.lifetime, logAnswer("window.addFullscreen")));
    return 1;
}

// Takes `addMouseMode(mode, {raw, owner})` and returns the connection that ends the request.
int WindowBinding::addMouseMode(lua_State* L) {
    const auto mode = lua::Stack::read<haylen::platform::Window::MouseMode>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kMouseRequestOptions});
    haylen::platform::Window::MouseModeOptions options;
    if (fields) {
        fields->read("raw", options.raw);
    }

    const lua::Owners::Listener listener = lua::Owners::readOwner(L, fields);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addMouseMode(mode, options, listener.lifetime, logAnswer("window.addMouseMode")));
    return 1;
}

// Takes `addOrientationLock(orientation, {owner})` and returns the connection that ends the request.
int WindowBinding::addOrientationLock(lua_State* L) {
    const auto orientation = lua::Stack::read<haylen::platform::Orientation>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addOrientationLock(orientation, listener.lifetime, logAnswer("window.addOrientationLock")));
    return 1;
}

// Takes `addStatusBar(statusBar, {owner})` and returns the connection that ends the request.
int WindowBinding::addStatusBar(lua_State* L) {
    const auto value = lua::Stack::read<haylen::platform::Window::StatusBar>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addStatusBar(value, listener.lifetime));
    return 1;
}

// Takes `addNavigationBar(visible, {owner})` and returns the connection that ends the request.
int WindowBinding::addNavigationBar(lua_State* L) {
    const bool visible = lua::Stack::read<bool>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addNavigationBar(visible, listener.lifetime));
    return 1;
}

// Takes `addKeepScreenOn({owner})` and returns the connection that ends the request.
int WindowBinding::addKeepScreenOn(lua_State* L) {
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 1);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addKeepScreenOn(listener.lifetime, logAnswer("window.addKeepScreenOn")));
    return 1;
}

// A rate that a script leaves out or passes as `nil` plays every refresh of the display.
std::optional<int> WindowBinding::readFrameRate(lua_State* L) {
    return lua_isnoneornil(L, 1) ? std::nullopt : std::optional(lua::Stack::read<int>(L, 1));
}

// Takes `addFrameRate(framesPerSecond, {owner})` and returns the connection that ends the request.
int WindowBinding::addFrameRate(lua_State* L) {
    const std::optional<int> value = readFrameRate(L);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, lua::Runtime::getEngine(L).getWindow().addFrameRate(value, listener.lifetime));
    return 1;
}

int WindowBinding::mouseMode(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getMouseMode());
    return 1;
}

int WindowBinding::mouseRaw(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isMouseRaw());
    return 1;
}

// Takes `setMouseModeAsync(mode, {raw, owner, cancel})`, where `raw` asks the mode `locked` for the raw movement of the mouse, and returns a promise of the answer.
int WindowBinding::setMouseMode(lua_State* L) {
    const haylen::platform::Window::MouseMode mode = lua::Stack::read<haylen::platform::Window::MouseMode>(L, 1);
    haylen::platform::Window::MouseModeOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kMouseModeOptions, lua::Promise::kTieOptions})) {
        fields->read("raw", options.raw);
    }

    haylen::platform::Window::requireMouseModeOptions(mode, options);
    haylen::platform::Window& window = lua::Runtime::getEngine(L).getWindow();
    return SystemAnswerBinding::ask(L, 2, "window.setMouseModeAsync", [mode, &options, &window](SystemAnswerBinding::Answer answer) { window.setMouseMode(mode, options, std::move(answer)); });
}

int WindowBinding::setKeyboardVisible(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setKeyboardVisible(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::orientation(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getOrientation());
    return 1;
}

int WindowBinding::lockOrientation(lua_State* L) {
    const auto orientation = lua::Stack::read<haylen::platform::Orientation>(L, 1);
    lua::Promise::checkOptions(L, 2);
    haylen::platform::Window& window = lua::Runtime::getEngine(L).getWindow();
    return SystemAnswerBinding::ask(L, 2, "window.lockOrientationAsync", [orientation, &window](SystemAnswerBinding::Answer answer) { window.lockOrientation(orientation, std::move(answer)); });
}

// Returns the fold across the window as a table with its `bounds` in design units, its `axis`, its `state` and whether it is `separating` and `occluding`, or `nil` without one.
int WindowBinding::fold(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::optional<haylen::platform::Fold> value = engine.getFold();
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 5);
    lua::Stack::push(L, toDesign(engine.getService<haylen::graphics::Viewport>(), value->bounds));
    lua_setfield(L, -2, "bounds");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Fold::Axis>::name(value->axis));
    lua_setfield(L, -2, "axis");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Fold::State>::name(value->state));
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, value->separating);
    lua_setfield(L, -2, "separating");
    lua::Stack::push(L, value->occluding);
    lua_setfield(L, -2, "occluding");
    return 1;
}

int WindowBinding::posture(lua_State* L) {
    const std::optional<haylen::platform::Fold> value = lua::Runtime::getEngine(L).getFold();
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::Fold::Posture>::name(value ? value->getPosture() : haylen::platform::Fold::Posture::Flat));
    return 1;
}

// Returns the areas of the window on each side of a separating fold as `Rect2D` values in design units, the left or top one first, or the whole window as the only one.
int WindowBinding::segments(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::math::Vec2 size = engine.getWindow().getFramebufferSize();
    const std::optional<haylen::platform::Fold> value = engine.getFold();
    const std::vector<haylen::math::Rect2D> areas = value ? value->getSegments(size) : std::vector<haylen::math::Rect2D>{{0.0F, 0.0F, size.x, size.y}};
    lua_createtable(L, static_cast<int>(areas.size()), 0);
    for (std::size_t index = 0; index < areas.size(); ++index) {
        lua::Stack::push(L, toDesign(engine.getService<haylen::graphics::Viewport>(), areas[index]));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the simulated fold as a preset name or a table of its axis, state and hinge, or `nil` while the device reports its own.
int WindowBinding::foldSimulation(lua_State* L) {
    const std::optional<haylen::platform::FoldSimulation>& simulation = lua::Runtime::getEngine(L).getFoldSimulation();
    if (!simulation) {
        lua_pushnil(L);
        return 1;
    }

    lua::JsonConverter::push(L, simulation->toJson());
    return 1;
}

// Simulates a fold by preset name or by a table of its axis, state and hinge with `setFoldSimulation(value)`, and `nil` goes back to the fold of the device.
int WindowBinding::setFoldSimulation(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    if (lua_isnoneornil(L, 1)) {
        engine.setFoldSimulation(std::nullopt);
        return 0;
    }

    engine.setFoldSimulation(haylen::platform::FoldSimulation::fromJson(lua::JsonConverter::read(L, 1)));
    return 0;
}

int WindowBinding::hasPointerDevice(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().hasPointerDevice());
    return 1;
}

int WindowBinding::round(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isScreenRound());
    return 1;
}

// Returns the ambient mode of the screen as a table of `active`, `lowBit` and `burnInProtection`.
int WindowBinding::ambient(lua_State* L) {
    const haylen::platform::Ambient value = lua::Runtime::getEngine(L).getAmbient();
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, value.active);
    lua_setfield(L, -2, "active");
    lua::Stack::push(L, value.lowBit);
    lua_setfield(L, -2, "lowBit");
    lua::Stack::push(L, value.burnInProtection);
    lua_setfield(L, -2, "burnInProtection");
    return 1;
}

int WindowBinding::hasKeyRepeats(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().hasKeyRepeats());
    return 1;
}

int WindowBinding::hasEdgeBack(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().hasEdgeBack());
    return 1;
}

int WindowBinding::statusBar(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getStatusBar());
    return 1;
}

int WindowBinding::setStatusBar(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setStatusBar(lua::Stack::read<haylen::platform::Window::StatusBar>(L, 1));
    return 0;
}

int WindowBinding::statusBarColor(lua_State* L) {
    const std::optional<haylen::math::Color> color = lua::Runtime::getEngine(L).getStatusBarColor();
    if (color) {
        lua::Stack::push(L, *color);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int WindowBinding::setStatusBarColor(lua_State* L) {
    lua::Runtime::getEngine(L).setStatusBarColor(lua_isnoneornil(L, 1) ? std::nullopt : std::optional(lua::Stack::read<haylen::math::Color>(L, 1)));
    return 0;
}

int WindowBinding::navigationBarVisible(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isNavigationBarVisible());
    return 1;
}

int WindowBinding::setNavigationBarVisible(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setNavigationBarVisible(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::systemGestures(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getSystemGestures());
    return 1;
}

int WindowBinding::setSystemGestures(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setSystemGestures(lua::Stack::read<haylen::platform::Window::SystemGestures>(L, 1));
    return 0;
}

int WindowBinding::redraw(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getRedraw());
    return 1;
}

// Returns the range of light that the window shows with `dynamicRange()`, and for a window of standard range the sentence that says why the GPU device makes no extended range here, or nil where it makes one.
int WindowBinding::dynamicRange(lua_State* L) {
    const haylen::gpu::Device::DynamicRange range = lua::Runtime::getEngine(L).getGraphics().getGpu().getDynamicRange();
    lua::Stack::push(L, range.extended ? haylen::platform::Window::DynamicRange::Extended : haylen::platform::Window::DynamicRange::Standard);
    if (range.extended || range.missing.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, range.missing);
    }

    return 2;
}

// Returns the colors that the window shows with `colorSpace()`, and for a window of sRGB the sentence that says why the GPU device makes no swapchain of Display P3 here, or nil where it makes one or the app asked for none.
int WindowBinding::colorSpace(lua_State* L) {
    const haylen::gpu::Device::Gamut gamut = lua::Runtime::getEngine(L).getGraphics().getGpu().getGamut();
    lua::Stack::push(L, gamut.displayP3 ? haylen::platform::Window::ColorSpace::DisplayP3 : haylen::platform::Window::ColorSpace::Srgb);
    if (gamut.displayP3 || gamut.missing.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, gamut.missing);
    }

    return 2;
}

int WindowBinding::setRedraw(lua_State* L) {
    lua::Runtime::getEngine(L).setRedraw(lua::Stack::read<haylen::platform::Window::Redraw>(L, 1));
    return 0;
}

// Takes `requestRedraw()` for the next frame and `requestRedraw({after, owner})` for the frame once the seconds passed, which the owner holds one of.
int WindowBinding::requestRedraw(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kRedrawOptions});
    if (!fields) {
        engine.requestRedraw();
        return 0;
    }

    double after = 0.0;
    fields->read("after", after);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, fields);
    engine.getFrames().requestFrameAfter(listener.lifetime, after);
    return 0;
}

int WindowBinding::backLeavesApp(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).canBackLeaveApp());
    return 1;
}

int WindowBinding::setBackLeavesApp(lua_State* L) {
    lua::Runtime::getEngine(L).setBackLeavesApp(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::keepScreenOn(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isScreenKeptOn());
    return 1;
}

int WindowBinding::setKeepScreenOn(lua_State* L) {
    const bool kept = lua::Stack::read<bool>(L, 1);
    lua::Promise::checkOptions(L, 2);
    haylen::platform::Window& window = lua::Runtime::getEngine(L).getWindow();
    return SystemAnswerBinding::ask(L, 2, "window.setKeepScreenOnAsync", [kept, &window](SystemAnswerBinding::Answer answer) { window.setKeepScreenOn(kept, std::move(answer)); });
}

int WindowBinding::frameRate(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getFrameRate());
    return 1;
}

int WindowBinding::setFrameRate(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setFrameRate(readFrameRate(L));
    return 0;
}

int WindowBinding::maxPixelDensity(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getMaxPixelDensity());
    return 1;
}

int WindowBinding::vsync(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isVsync());
    return 1;
}

int WindowBinding::setVsync(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setVsync(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::setMaxPixelDensity(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setMaxPixelDensity(lua_isnoneornil(L, 1) ? std::nullopt : std::optional(static_cast<float>(luaL_checknumber(L, 1))));
    return 0;
}

int WindowBinding::canBeTransparent(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().canBeTransparent());
    return 1;
}

int WindowBinding::transparent(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isTransparent());
    return 1;
}

int WindowBinding::setTransparent(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setTransparent(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::decorated(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isDecorated());
    return 1;
}

int WindowBinding::setDecorated(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setDecorated(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::alwaysOnTop(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isAlwaysOnTop());
    return 1;
}

int WindowBinding::setAlwaysOnTop(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setAlwaysOnTop(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::showInTaskbar(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isShownInTaskbar());
    return 1;
}

int WindowBinding::setShowInTaskbar(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setShowInTaskbar(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::focusable(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().isFocusable());
    return 1;
}

int WindowBinding::setFocusable(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().setFocusable(lua::Stack::read<bool>(L, 1));
    return 0;
}

int WindowBinding::frame(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getFrame());
    return 1;
}

int WindowBinding::setFrame(lua_State* L) {
    const auto value = lua::Stack::read<haylen::math::Rect2D>(L, 1);
    luaL_argcheck(L, value.width > 0.0F && value.height > 0.0F, 1, "positive width and height expected");
    lua::Runtime::getEngine(L).getWindow().setFrame(value);
    return 0;
}

// Moves the window with `place(position)`, where the position reads like the one of `haylen.json` and keeps the size of the window unless it fills the area. A wrong position names the key `position` of `window.place`.
int WindowBinding::place(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::core::Json call = haylen::core::Json::object();
    call["position"] = lua::JsonConverter::read(L, 1);

    const haylen::core::JsonReader arguments(call, "window.place");
    const haylen::platform::WindowPlacement placement = haylen::platform::WindowPlacement::fromJson(arguments.at("position"));
    haylen::platform::Window& window = engine.getWindow();
    window.setFrame(placement.resolve(engine.getDisplays().getAll(), window.getFrame().getSize()));
    return 0;
}

int WindowBinding::mousePassthrough(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getWindow().getMousePassthrough());
    return 1;
}

// Takes `off`, `whole` or a list of regions that keep the mouse, in design units that follow the viewport of the moment or in framebuffer pixels when the option `units` is `pixels`.
int WindowBinding::setMousePassthrough(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    if (lua_type(L, 1) == LUA_TSTRING) {
        const auto mode = lua::Stack::read<haylen::platform::Window::Passthrough>(L, 1);
        luaL_argcheck(L, mode != haylen::platform::Window::Passthrough::Regions, 1, "the list of the regions expected, not \"regions\"");
        engine.getWindow().setMousePassthrough(mode, {});
        return 0;
    }

    luaL_argexpected(L, lua_istable(L, 1), 1, "\"off\", \"whole\" or table of regions");
    Units units = Units::Design;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kPassthroughFields})) {
        fields->read("units", units);
    }

    std::vector<haylen::math::Polygon2D::Outline> regions;
    const lua_Integer count = static_cast<lua_Integer>(lua_rawlen(L, 1));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, 1, index);
        regions.push_back(readRegion(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    if (units == Units::Design) {
        const haylen::graphics::Viewport& viewport = engine.getService<haylen::graphics::Viewport>();
        for (haylen::math::Polygon2D::Outline& region : regions) {
            for (haylen::math::Vec2& point : region) {
                point = viewport.toFramebuffer(point);
            }
        }
    }

    engine.getWindow().setMousePassthrough(haylen::platform::Window::Passthrough::Regions, regions);
    return 0;
}

int WindowBinding::startDrag(lua_State* L) {
    lua::Runtime::getEngine(L).getWindow().startDrag();
    return 0;
}

int WindowBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"attached", &lua::Binding::native<&attached>}, {"framebufferSize", &lua::Binding::native<&framebufferSize>}, {"pixelDensity", &lua::Binding::native<&pixelDensity>}, {"fullscreen", &lua::Binding::native<&fullscreen>}, {"setFullscreenAsync", &lua::Binding::native<&setFullscreen>}, {"resizable", &lua::Binding::native<&resizable>}, {"setResizable", &lua::Binding::native<&setResizable>}, {"setTitle", &lua::Binding::native<&setTitle>}, {"cursor", &lua::Binding::native<&cursor>}, {"setCursor", &lua::Binding::native<&setCursor>}, {"addCursor", &lua::Binding::native<&addCursor>}, {"addFullscreen", &lua::Binding::native<&addFullscreen>}, {"addMouseMode", &lua::Binding::native<&addMouseMode>}, {"addOrientationLock", &lua::Binding::native<&addOrientationLock>}, {"addStatusBar", &lua::Binding::native<&addStatusBar>}, {"addNavigationBar", &lua::Binding::native<&addNavigationBar>}, {"addKeepScreenOn", &lua::Binding::native<&addKeepScreenOn>}, {"addFrameRate", &lua::Binding::native<&addFrameRate>}, {"mouseMode", &lua::Binding::native<&mouseMode>}, {"mouseRaw", &lua::Binding::native<&mouseRaw>}, {"setMouseModeAsync", &lua::Binding::native<&setMouseMode>}, {"setKeyboardVisible", &lua::Binding::native<&setKeyboardVisible>}, {"orientation", &lua::Binding::native<&orientation>}, {"lockOrientationAsync", &lua::Binding::native<&lockOrientation>}, {"statusBar", &lua::Binding::native<&statusBar>}, {"setStatusBar", &lua::Binding::native<&setStatusBar>}, {"statusBarColor", &lua::Binding::native<&statusBarColor>}, {"setStatusBarColor", &lua::Binding::native<&setStatusBarColor>}, {"navigationBarVisible", &lua::Binding::native<&navigationBarVisible>}, {"setNavigationBarVisible", &lua::Binding::native<&setNavigationBarVisible>}, {"systemGestures", &lua::Binding::native<&systemGestures>}, {"setSystemGestures", &lua::Binding::native<&setSystemGestures>}, {"redraw", &lua::Binding::native<&redraw>}, {"dynamicRange", &lua::Binding::native<&dynamicRange>}, {"colorSpace", &lua::Binding::native<&colorSpace>}, {"setRedraw", &lua::Binding::native<&setRedraw>}, {"requestRedraw", &lua::Binding::native<&requestRedraw>}, {"fold", &lua::Binding::native<&fold>}, {"posture", &lua::Binding::native<&posture>}, {"segments", &lua::Binding::native<&segments>}, {"foldSimulation", &lua::Binding::native<&foldSimulation>}, {"setFoldSimulation", &lua::Binding::native<&setFoldSimulation>}, {"round", &lua::Binding::native<&round>}, {"ambient", &lua::Binding::native<&ambient>}, {"hasPointerDevice", &lua::Binding::native<&hasPointerDevice>}, {"hasKeyRepeats", &lua::Binding::native<&hasKeyRepeats>}, {"hasEdgeBack", &lua::Binding::native<&hasEdgeBack>}, {"backLeavesApp", &lua::Binding::native<&backLeavesApp>}, {"setBackLeavesApp", &lua::Binding::native<&setBackLeavesApp>}, {"keepScreenOn", &lua::Binding::native<&keepScreenOn>}, {"setKeepScreenOnAsync", &lua::Binding::native<&setKeepScreenOn>}, {"frameRate", &lua::Binding::native<&frameRate>}, {"setFrameRate", &lua::Binding::native<&setFrameRate>}, {"setVsync", &lua::Binding::native<&setVsync>}, {"vsync", &lua::Binding::native<&vsync>}, {"maxPixelDensity", &lua::Binding::native<&maxPixelDensity>}, {"setMaxPixelDensity", &lua::Binding::native<&setMaxPixelDensity>}, {"canBeTransparent", &lua::Binding::native<&canBeTransparent>}, {"transparent", &lua::Binding::native<&transparent>}, {"setTransparent", &lua::Binding::native<&setTransparent>}, {"decorated", &lua::Binding::native<&decorated>}, {"setDecorated", &lua::Binding::native<&setDecorated>}, {"alwaysOnTop", &lua::Binding::native<&alwaysOnTop>}, {"setAlwaysOnTop", &lua::Binding::native<&setAlwaysOnTop>}, {"showInTaskbar", &lua::Binding::native<&showInTaskbar>}, {"setShowInTaskbar", &lua::Binding::native<&setShowInTaskbar>}, {"focusable", &lua::Binding::native<&focusable>}, {"setFocusable", &lua::Binding::native<&setFocusable>}, {"frame", &lua::Binding::native<&frame>}, {"setFrame", &lua::Binding::native<&setFrame>}, {"place", &lua::Binding::native<&place>}, {"mousePassthrough", &lua::Binding::native<&mousePassthrough>}, {"setMousePassthrough", &lua::Binding::native<&setMousePassthrough>}, {"startDrag", &lua::Binding::native<&startDrag>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void WindowBinding::install(lua_State* L) {
    lua::core::EventsBinding::addPayload<haylen::core::Engine::WindowFoldChanged>(&pushFoldChanged);
    lua::core::EventsBinding::addPayload<haylen::core::Engine::WindowCutoutsChanged>(&pushCutoutsChanged);
    lua::Binding::preload(L, "haylen.window", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::platform
