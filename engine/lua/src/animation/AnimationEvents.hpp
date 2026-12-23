#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Json.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::animation {

// The events of the animation objects of both dimensions, which each object hears with `on(event, listener[, {owner}])`, and which call the listener with one table `{name, time, data, frame}`, or `{name, time, camera}` for the cut of a timeline to another camera.
class AnimationEvents final {
  public:
    enum class Kind : std::uint8_t {
        Frame,
        Event,
        Complete,
        CameraCut,
    };

    // What one event tells a listener: the name of the event, or of the clip or the timeline for the others, the time in it, the data of the event, the frame counted from zero of an event of a sprite, and what adds the fields that one kind of object alone has to the table on the top of the stack.
    struct Payload {
        std::string_view name;
        float time = 0.0F;
        const haylen::core::Json* data = nullptr;
        std::optional<std::size_t> frame{};
        const haylen::core::FunctionRef<void(lua_State*)>* fields = nullptr;
    };

    // Marks the Lua call that advances an animation object while it lives, so the listeners of the object run on that call and their errors reach its caller.
    class UpdateScope final {
      public:
        explicit UpdateScope(lua_State* L) noexcept : previous(updating) {
            updating = L;
        }
        ~UpdateScope() {
            updating = previous;
        }

        UpdateScope(const UpdateScope&) = delete;
        UpdateScope& operator=(const UpdateScope&) = delete;

      private:
        lua_State* previous;
    };

    // Reads the name of the event at index 2 and raises an error that names the object and its events unless it is one of them.
    [[nodiscard]] static Kind readKind(lua_State* L, std::string_view object, std::span<const Kind> kinds);

    // Calls a listener with the table of the payload: on the call that advances the object, or on the main thread, which reports the error of the listener, outside one.
    static void notify(const lua::Owners::Function& function, lua_State* main, const Payload& payload);

  private:
    // The state of the Lua call that advances an animation object, where its listeners run.
    inline static lua_State* updating = nullptr;

    static void call(const lua::Owners::Function& function, lua_State* state, const Payload& payload, bool reported);
};

} // namespace haylen::lua::animation

namespace haylen::core {

template <> struct EnumNames<haylen::lua::animation::AnimationEvents::Kind> : EnumTable<haylen::lua::animation::AnimationEvents::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"frame", Value::Frame}, {"event", Value::Event}, {"complete", Value::Complete}, {"cameraCut", Value::CameraCut}}};
};

} // namespace haylen::core
