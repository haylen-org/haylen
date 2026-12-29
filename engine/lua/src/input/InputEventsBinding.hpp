#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::graphics {
class Viewport;
}

namespace haylen::lua::input {

// Sets the function `emit` of `haylen.input`, which posts input of the player that the engine handles at the start of the next frame as the input of the platform, so the filters, the UI, the gestures, the listeners and the action map read it.
class InputEventsBinding final {
  public:
    // Sets the functions of posted input on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // The input that is read and the place of the mouse that the next input moves from, in the pixels of the framebuffer.
    struct Reading {
        const haylen::graphics::Viewport& viewport;
        haylen::input::KeyModifiers modifiers;
        haylen::math::Vec2 mouse;
    };

    static constexpr std::array<std::string_view, 15> kEventFields{"type", "key", "repeat", "modifiers", "character", "button", "x", "y", "deltaX", "deltaY", "scrollX", "scrollY", "precise", "rotation", "touches"};
    static constexpr std::array<std::string_view, 4> kTouchFields{"id", "x", "y", "changed"};
    static constexpr std::array<std::string_view, 4> kModifierFields{"shift", "control", "alt", "super"};

    [[nodiscard]] static bool isPosted(haylen::platform::Event::Type type) noexcept;
    [[nodiscard]] static haylen::platform::Event readEntry(lua_State* L, lua_Integer entry, Reading& reading);
    [[nodiscard]] static haylen::platform::Event readEvent(lua_State* L, int index, Reading& reading);
    static void readTouches(lua_State* L, const Reading& reading, haylen::platform::Event& event);
    [[nodiscard]] static haylen::input::KeyModifiers readModifiers(lua_State* L);
    [[nodiscard]] static char32_t readCharacter(lua_State* L);
    [[nodiscard]] static bool takes(haylen::platform::Event::Type type, std::string_view field) noexcept;
    static void requireFields(const haylen::platform::Event& event, bool hasKey, bool hasCharacter, bool hasTouches);
    static void followModifier(haylen::input::Key key, bool down, haylen::input::KeyModifiers& modifiers) noexcept;

    static int emit(lua_State* L);
};

} // namespace haylen::lua::input
