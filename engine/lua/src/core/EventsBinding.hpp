#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string_view>
#include <typeindex>
#include <unordered_map>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/Reference.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.events`, the event bus of the engine for Lua: listeners by event name with channels, priorities, filters, owners and consumption, and events delivered at once or at the end of the frame. An event of the engine reaches Lua listeners as one table of the registered fields of its type, or as the table that the binding of its context makes for it, such as the fold of `windowFoldChanged`. An event that a script emits by a name that no type of the engine has carries the values that the script gave.
class EventsBinding final {
  public:
    static void install(lua_State* L);

    // Subscribes the function at index to the event named at index with the listen options at index, or 0 for none, and ties it to the owner at index, or 0 for none. Scenes listen through it.
    static haylen::core::Connection subscribe(lua_State* L, int name, int function, int options, int owner);

    // Lets Lua listeners receive the event of type `T` as the one Lua value that the function pushes, instead of the table of its registered fields, for an event whose value holds more than its fields, such as a list. A context adds the events it publishes when it installs its Lua module.
    template <typename T> static void addPayload(void (*push)(lua_State* L, const T& value)) {
        payloads.insert_or_assign(std::type_index(typeid(T)), [push](lua_State* L, const void* value) { push(L, *static_cast<const T*>(value)); });
    }

  private:
    using Payload = std::function<void(lua_State*, const void*)>;

    static constexpr std::array<std::string_view, 5> kListenFields{"channel", "priority", "once", "owner", "filter"};

    static std::unordered_map<std::type_index, Payload>& payloads;

    // The address that keys the table of the events that scripts declared in the registry of the Lua state.
    static const char kScriptEvents;

    // The values of an event that a script emits, which sit on the stack of the emitting thread, or which a script posts, packed in a table until the end of the frame.
    struct Arguments {
        lua_State* state = nullptr;
        int first = 0;
        int count = 0;
        std::shared_ptr<lua::Reference> table;
    };

    // Returns the event type that scripts know by the name, and declares an event of scripts when no type has the name.
    [[nodiscard]] static const haylen::core::TypeDescriptor& findEvent(lua_State* L, std::string_view name);

    // Returns the event type of a script for the name, and raises an error for an event that the engine or a plugin publishes.
    [[nodiscard]] static const haylen::core::TypeDescriptor& findScriptEvent(lua_State* L, std::string_view name);

    // Pushes the values of the event onto `L` and returns how many there are.
    static int pushPayload(lua_State* L, const haylen::core::EventBus::Event& event);

    // Calls the function with the values of the event and returns whether it returned a true value. Events emitted from Lua run the function on the emitting thread, where errors reach the emitter, and other events run it on the main thread in a protected call.
    [[nodiscard]] static bool invoke(const lua::Owners::Function& function, lua_State* main, const haylen::core::EventBus::Event& event);

    // Returns the values of an event that a script of the Lua state declared, or null for any other event.
    [[nodiscard]] static const Arguments* getArguments(lua_State* L, const haylen::core::EventBus::Event& event) noexcept;

    static int emitOn(lua_State* L, std::string_view channel, int first);
    static int postOn(lua_State* L, std::string_view channel, int first);

    static int on(lua_State* L);
    static int emit(lua_State* L);
    static int emitTo(lua_State* L);
    static int post(lua_State* L);
    static int postTo(lua_State* L);
    static int topics(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
