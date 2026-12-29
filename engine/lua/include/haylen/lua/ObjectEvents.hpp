#pragma once

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

// The events of a bound object, which its method `on(event, listener, options)` connects to and its binding calls when the object reports them. A listener ends with its owner, the default owner without one, or the `Connection` that `on` returns, and the listeners of an event run in the order they connected. A listener may connect and disconnect listeners while an event runs, and one that connects is first called by the next event.
class ObjectEvents final {
  public:
    // Takes the name of the object in messages, such as `3D physics world`, and the enum of its events, whose values run from 0 and which Lua names by the names of the enum.
    template <typename Event> ObjectEvents(std::string_view object, std::type_identity<Event>) : type(object), events(haylen::core::EnumNames<Event>::kNames.size()) {
        for (const auto& [name, value] : haylen::core::EnumNames<Event>::kNames) {
            Entry& entry = events.at(static_cast<std::size_t>(value));
            entry.name = name;
            entry.signal = std::make_unique<Signal>();
        }
    }

    ObjectEvents(const ObjectEvents&) = delete;
    ObjectEvents& operator=(const ObjectEvents&) = delete;

    // Connects the listener of `on(event, listener, options)`, whose event name is at `index`, its function after it and its options after that, and pushes its connection. Without an owner the listener belongs to the default owner, or without one to the object at `fallback`, which the call names when the Lua value of the object holds these events, so a listener that refers to the object never keeps it alive. Raises `The <object> has no event "<name>". Its events are "<a>" and "<b>".` for a name the object lacks.
    void connect(lua_State* L, int index, int fallback = 0);

    // Whether a listener of the event may run, so a binding makes the values of an event only when something hears it.
    template <typename Event> [[nodiscard]] bool isHeard(Event event) const {
        return !events[static_cast<std::size_t>(event)].signal->empty();
    }

    // Calls every listener of the event with the `count` values at the top of the stack, and pops them. The error of a listener reaches the caller.
    template <typename Event> void dispatch(lua_State* L, Event event, int count) {
        dispatchValue(L, static_cast<std::size_t>(event), count);
    }

  private:
    // Each listener receives the state, the index of the first value and the count of the values.
    using Signal = haylen::core::Signal<lua_State*, int, int>;

    struct Entry {
        std::string_view name;
        std::unique_ptr<Signal> signal;
    };

    void dispatchValue(lua_State* L, std::size_t value, int count);

    // Names the events as a sentence does, such as `"begin" and "end"`.
    [[nodiscard]] std::string describeNames() const;

    std::string_view type;
    std::vector<Entry> events;
};

template <> struct Type<ObjectEvents> {
    static constexpr const char* kName = "haylen.ObjectEvents";
    using Storage = ObjectEvents;
};

} // namespace haylen::lua
