#pragma once

#include <lua.hpp>

#include <memory>
#include <string>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes {

// How the hooks of a component type of Lua find the events of the other components of their node: for each component type a function that takes the component and returns the object whose method `on` hears its events, such as `physics3d.bodyEvents` for `body3d`. The bindings of the engine add theirs as they install, and `nodes.addComponentEvents` adds those of an app and its plugins, each of which is a link of this class.
class ComponentEvents final : public haylen::core::Connection::Link {
  public:
    ComponentEvents(lua_State* mainThread, std::string typeName, const lua::Owners::Listener& listener);

    // Adds the source of a type of the engine.
    static void add(lua_State* L, const char* typeName, lua_CFunction source);

    // Adds the function at index 2 as the source of the component type named at index 1, with the options of an owner at index 3, and pushes the connection that removes it.
    static int addSource(lua_State* L);

    // Pushes the object of the events of the component at the index. Throws `std::invalid_argument` when nothing added a source for its type.
    static void push(lua_State* L, int component, const std::string& typeName);

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override {
        return connected;
    }
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

  private:
    // The table of the registry that holds the sources by the names of their types.
    static constexpr const char* kSources = "haylen.componentEvents";
    static constexpr const char* kLinkType = "haylen.componentEventsLink";

    static void pushSources(lua_State* L);

    // Calls the function of the link that the first upvalue holds with the component.
    static int callSource(lua_State* L);

    // Makes the function that calls the link the source of its type in the table of the sources at the index.
    static void setSource(lua_State* L, int sources, const std::shared_ptr<ComponentEvents>& link);

    // Returns the link of the source at the index, or null for a source of the engine or a value that is none.
    [[nodiscard]] static std::shared_ptr<ComponentEvents> findLink(lua_State* L, int source);
    static int collect(lua_State* L);

    lua_State* main;
    std::string name;
    std::shared_ptr<lua::Owners::Function> function;
    haylen::core::Lifetime owner;

    // The source of an owner that retires whose place this one took, which returns when this one leaves first.
    std::shared_ptr<ComponentEvents> previous;
    bool connected = true;
    bool blocked = false;
};

} // namespace haylen::lua::nodes
