#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/input/ActionMap.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {
class WeakReference;

template <> struct Type<haylen::input::ActionMap> {
    static constexpr const char* kName = "haylen.ActionMap";
    using Storage = std::shared_ptr<haylen::input::ActionMap>;
};

} // namespace haylen::lua

namespace haylen::lua::input {

// Installs the `ActionMap` class of `haylen.input` and the functions of the module that read and change the default action map, which work like the methods of the map that `input.actions()` returns.
class ActionMapBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions of the action maps on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Reads the keys of the devices that the table at index holds into the devices, whose other values stay as they are.
    static void readDevices(lua_State* L, const lua::Options& fields, int index, haylen::input::ActionMap::Devices& devices);
    static void pushDevices(lua_State* L, const haylen::input::ActionMap::Devices& devices);

    // Loads into the map the document table or the path of a JSON file in the content folder at index.
    static int load(lua_State* L, haylen::input::ActionMap& map, int first);

    static constexpr std::array<std::string_view, 5> kDeviceOptions{"keyboard", "mouse", "gamepad", "virtual", "virtualPrefix"};

  private:
    using Operation = int (*)(lua_State*, haylen::input::ActionMap&, int);

    static constexpr std::array<std::string_view, 1> kMapOptions{"actions"};
    static constexpr std::array<std::string_view, 2> kContextOptions{"priority", "enabled"};
    static constexpr std::array<std::string_view, 2> kDirectionOptions{"back", "forward"};
    static constexpr std::array<std::string_view, 1> kPlayOptions{"player"};

    // Runs an operation on the map of the method call, whose arguments follow the map, or on the default map of the module function.
    template <Operation Run> static int onMap(lua_State* L);
    template <Operation Run> static int onDefault(lua_State* L);

    template <bool (haylen::input::ActionMap::*Read)(std::string_view) const noexcept> static int readFlag(lua_State* L, haylen::input::ActionMap& map, int first);

    static int save(lua_State* L, haylen::input::ActionMap& map, int first);
    static int names(lua_State* L, haylen::input::ActionMap& map, int first);
    static int define(lua_State* L, haylen::input::ActionMap& map, int first);
    static int remove(lua_State* L, haylen::input::ActionMap& map, int first);
    static int clear(lua_State* L, haylen::input::ActionMap& map, int first);
    static int definition(lua_State* L, haylen::input::ActionMap& map, int first);
    static int setPressThreshold(lua_State* L, haylen::input::ActionMap& map, int first);
    static int value(lua_State* L, haylen::input::ActionMap& map, int first);
    static int vector(lua_State* L, haylen::input::ActionMap& map, int first);
    static int consumePress(lua_State* L, haylen::input::ActionMap& map, int first);
    static int stepButtons(lua_State* L, haylen::input::ActionMap& map, int first);
    static int setContext(lua_State* L, haylen::input::ActionMap& map, int first);
    static int removeContext(lua_State* L, haylen::input::ActionMap& map, int first);
    static int contexts(lua_State* L, haylen::input::ActionMap& map, int first);
    static int play(lua_State* L, haylen::input::ActionMap& map, int first);
    static int stop(lua_State* L, haylen::input::ActionMap& map, int first);

    static void deliver(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, const haylen::input::ActionMap::Edge& edge);

    static int on(lua_State* L);
    static int newActionMap(lua_State* L);
    static int actions(lua_State* L);
    static int devices(lua_State* L);
    static int setDevices(lua_State* L);
    static int pressThreshold(lua_State* L);
    static int assignPressThreshold(lua_State* L);
    static int facing(lua_State* L);
    static int setFacing(lua_State* L);
    static int frozen(lua_State* L);
    static int setFrozen(lua_State* L);
    static int directions(lua_State* L);
    static int setDirections(lua_State* L);
};

} // namespace haylen::lua::input
