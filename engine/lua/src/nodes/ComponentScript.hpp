#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/Phase.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"

namespace haylen::lua::nodes {

// The hooks of a component type of Lua: functions that every component of the type runs with a table of its own, `self`, which holds its node, its component and its state, reads and writes the properties of the component by their names and finds the methods of the type. A phase calls its hook for every component in one protected call, so the engine enters Lua once for each type and phase.
class ComponentScript final {
  public:
    enum class State : std::uint8_t {
        // The component waits for the first phase that runs while its node is on, which calls `start`.
        Waiting,
        Running,

        // The `start` of the component failed, so its hooks rest until a hot reload brings other ones.
        Failed,
        Ended,
    };

    // The script of one component. The pool of the component and the phase that runs share it, so a component that goes in the middle of a phase is ended for that phase too.
    struct Instance {
        haylen::nodes::Node node{};
        State state = State::Waiting;
        lua::Reference self{};

        // The owner of the handlers of `events`, for a type that has some.
        lua::Reference listeners{};

        // The revision of the hooks that `self` finds its methods in.
        std::uint32_t revision = 0;
    };

    // The keys of the table of a component type that belong to its hooks.
    static constexpr std::array<std::string_view, 8> kFields{"start", "stop", "fixedUpdate", "update", "lateUpdate", "afterTransforms", "methods", "events"};

    ComponentScript(lua_State* mainThread, std::string typeName, std::vector<haylen::nodes::Phase> hookPhases, std::shared_ptr<lua::Owners::Function> hookTable);

    // Reads the hooks of the type that the table at the index describes, which the owner at `owner` keeps, which are empty for a type without any. Throws `std::invalid_argument` for a hook, a method or an event that is no function, and for a property that takes the name of a field or a method of `self`.
    [[nodiscard]] static std::shared_ptr<ComponentScript> read(lua_State* L, int index, const std::string& typeName, std::span<const PropertySlots::Property> properties, int owner);

    // Whether the type has no hook, method or event, so its components have no `self`.
    [[nodiscard]] bool isEmpty() const noexcept {
        return hooks == nullptr;
    }

    // Follows the hooks of the type before a hot reload, so every `self` that they made goes on with these ones.
    void follow(const ComponentScript& previous) noexcept {
        revision = previous.revision + 1;
    }

    // Pushes the `self` of the component, or nil for one that no hook ran for yet.
    void pushSelf(lua_State* L, Instance& instance) const;

    // The phases that the hooks name.
    [[nodiscard]] const std::vector<haylen::nodes::Phase>& getPhases() const noexcept {
        return phases;
    }

    // Calls the hook of the phase for each component of the type whose node is on, and `start` before it for one that waits. The first error ends the phase and reaches the engine, and a component whose `start` failed never runs.
    void run(haylen::nodes::Phase phase, float seconds, std::span<const std::shared_ptr<Instance>> instances, const std::shared_ptr<const haylen::nodes::ComponentType>& type) const;

    // Ends the script of a component that leaves its node: calls `stop` when it started, and releases what `self` owns.
    void stop(const std::shared_ptr<Instance>& instance) const;

    // Ends what the `self` of a component owns and lets go of it, without a call of `stop`.
    void release(Instance& instance) const;

  private:
    // The field of the table of the hooks that holds the metatable of `self`.
    static constexpr const char* kMetatable = "metatable";
    // The key of `events` that names the events of the node itself.
    static constexpr std::string_view kNodeEvents = "node";
    static constexpr std::array<std::string_view, 2> kSelfFields{"node", "component"};

    // Replaces the table of functions at the top of the stack with a copy, so what the app does with its table later changes nothing.
    static void copyFunctions(lua_State* L, std::string_view field, const std::string& typeName);

    // Replaces the field `events` at the top of the stack, a table of functions by the name of an event for each component type, with a copy.
    static void copyEvents(lua_State* L, const std::string& typeName);

    // Throws when a method or a property takes a name that `self` holds already.
    static void checkNames(lua_State* L, int methods, const std::string& typeName, std::span<const PropertySlots::Property> properties);
    [[nodiscard]] static bool holdsMethod(lua_State* L, int methods, const char* name);
    static void pushMetatable(lua_State* L, int methods);
    static int getHooks(lua_State* L);

    // Pushes the table of the hooks and returns `true`, or pushes nothing and returns `false` once the owner of the type is gone.
    [[nodiscard]] bool pushHooks(lua_State* L) const;

    void callPhase(lua_State* L, haylen::nodes::Phase phase, float seconds, std::span<const std::shared_ptr<Instance>> instances, const std::shared_ptr<const haylen::nodes::ComponentType>& type, std::shared_ptr<Instance>& starting) const;
    void start(lua_State* L, int table, Instance& instance, const std::shared_ptr<const haylen::nodes::ComponentType>& type) const;

    // Takes the `self` of a component from the hooks before a hot reload to these ones: it finds the new methods and its node and components call the new handlers, and a component whose `start` failed starts again.
    void refresh(lua_State* L, int table, Instance& instance) const;

    // Connects the handlers of `events` to the node and to its other components, in place of those that the component had.
    void connect(lua_State* L, int table, Instance& instance) const;
    static void disconnect(lua_State* L, Instance& instance);

    // Pushes the object whose method `on` hears the events that the key of `events` names. Throws `std::invalid_argument` for a component that the node lacks.
    void pushSource(lua_State* L, const haylen::nodes::Node& node, const std::string& source) const;

    // Returns the property that the key at index 2 names in the component of the `self` at index 1, with that component, or null for any other key.
    [[nodiscard]] static const haylen::core::TypeDescriptor::Property* findProperty(lua_State* L, haylen::nodes::Component*& component);
    static int readMember(lua_State* L);
    static int writeMember(lua_State* L);

    // Calls the handler of an event in the first upvalue with the `self` in the second one and the values of the event.
    static int callHandler(lua_State* L);

    lua_State* main;
    std::string name;
    std::vector<haylen::nodes::Phase> phases;

    // A function that returns the table of the hooks, so the owner of the type keeps the hooks as it keeps every function.
    std::shared_ptr<lua::Owners::Function> hooks;
    std::uint32_t revision = 0;
};

} // namespace haylen::lua::nodes
