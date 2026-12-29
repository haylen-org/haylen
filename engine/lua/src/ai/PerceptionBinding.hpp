#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/ai/Perception.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::ai::Perception> {
    static constexpr const char* kName = "haylen.Perception";
    using Storage = std::shared_ptr<haylen::ai::Perception>;
};

} // namespace haylen::lua

namespace haylen::lua::ai {

// Installs the `Perception` class of `haylen.ai`: the memory of the stimuli of an agent, its records as tables and the events `perceived`, `lost` and `forgotten`. The senses of a physics world that publish into a perception attach it to their world, which gives its targets as bodies and its positions in the vectors of the dimension of the world, and dispatch its events once the world steps.
class PerceptionBinding final {
  public:
    static constexpr std::array<std::string_view, 2> kOptionFields{"forgetAfter", "maxRecords"};
    static constexpr std::array<std::string_view, 5> kStimulusFields{"target", "sense", "team", "position", "strength"};

    static void install(lua_State* L);

    // Sets `newPerception` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Pushes a new Lua perception of the C++ one.
    static void push(lua_State* L, std::shared_ptr<haylen::ai::Perception> perception);

    // Ties the perception at the index to the world at `worldIndex`, whose function at `resolverIndex` turns the number of a target into its body, or `nil` once the body is gone, and a body into its number, and whose positions have two dimensions when `planar` is set. Raises `A perception serves the senses of one physics world.` for a perception tied to another world.
    static void attach(lua_State* L, int perceptionIndex, int worldIndex, int resolverIndex, bool planar);

    // Calls the listeners of the events of the last update of the perception at the index.
    static void dispatch(lua_State* L, int perceptionIndex);

  private:
    [[nodiscard]] static haylen::ai::Perception& check(lua_State* L);
    // A target that a script names: a whole number of the app, or a body by its id.
    struct Target {
        std::uint64_t number = 0;
        bool body = false;
    };

    [[nodiscard]] static Target readTarget(lua_State* L, int perceptionIndex, int index);
    static void pushRecord(lua_State* L, int perceptionIndex, const haylen::ai::Perception::Record& record);
    static void pushTarget(lua_State* L, int perceptionIndex, const haylen::ai::Perception::Record& record);

    static int create(lua_State* L);
    static int report(lua_State* L);
    static int update(lua_State* L);
    static int on(lua_State* L);
    static int records(lua_State* L);
    static int find(lua_State* L);
    static int strongest(lua_State* L);
    static int forget(lua_State* L);
    static int clear(lua_State* L);
    static int time(lua_State* L);
    static int getSize(lua_State* L);
    static int getForgetAfter(lua_State* L);
    static int setForgetAfter(lua_State* L);
    static int getMaxRecords(lua_State* L);
    static int setMaxRecords(lua_State* L);
};

} // namespace haylen::lua::ai
