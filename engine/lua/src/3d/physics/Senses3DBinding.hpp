#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "3d/physics/ScriptedSense3D.hpp"
#include "3d/physics/ScriptedSenses3D.hpp"
#include "haylen/3d/physics/Hearing3D.hpp"
#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/Sight3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedSenses3D> {
    static constexpr const char* kName = "haylen.Senses3D";
    using Storage = std::shared_ptr<lua::physics3d::ScriptedSenses3D>;
};

template <> struct Type<lua::physics3d::ScriptedSense3D<haylen::physics3d::Sight3D>> {
    static constexpr const char* kName = "haylen.Sight3D";
    using Storage = lua::physics3d::ScriptedSense3D<haylen::physics3d::Sight3D>;
};

template <> struct Type<lua::physics3d::ScriptedSense3D<haylen::physics3d::Hearing3D>> {
    static constexpr const char* kName = "haylen.Hearing3D";
    using Storage = lua::physics3d::ScriptedSense3D<haylen::physics3d::Hearing3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Sight3D` and `Hearing3D` classes of `haylen.physics3d`, which `physics3d.newSight` and `physics3d.newHearing` make on a body, the noises of `world:reportNoise`, and the dispatch of the events of their perceptions once their world steps.
class Senses3DBinding final {
  public:
    static constexpr std::array<std::string_view, 9> kSightFields{"perception", "angle", "range", "loseRange", "eye", "forward", "mask", "occluders", "enabled"};
    static constexpr std::array<std::string_view, 7> kHearingFields{"perception", "range", "ear", "mask", "occlusion", "occluders", "enabled"};
    static constexpr std::array<std::string_view, 4> kNoiseFields{"range", "loudness", "source", "team"};

    static void install(lua_State* L);

    // Sets `newSight` and `newHearing` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // The method `world:reportNoise(position, options)` of `PhysicsWorld3D`.
    static int reportNoise(lua_State* L);

    // Calls the listeners of the events of every perception that the senses of the world at the index updated in its last step.
    static void dispatch(lua_State* L, int worldIndex);

  private:
    using Sight = ScriptedSense3D<haylen::physics3d::Sight3D>;
    using Hearing = ScriptedSense3D<haylen::physics3d::Hearing3D>;

    // Pushes the senses of the Lua world object at the index, which it makes the first time.
    [[nodiscard]] static std::shared_ptr<ScriptedSenses3D> pushSenses(lua_State* L, int worldIndex);

    // Reads the perception of the options at the index, or pushes a new one, and leaves the Lua perception on the stack.
    [[nodiscard]] static std::shared_ptr<haylen::ai::Perception> pushPerception(lua_State* L, int index);

    // Gives a new sense at the top of the stack its user value with the world and the perception below it, ties the perception to the world and keeps it in the senses.
    static void bindSense(lua_State* L, int worldIndex, int sensesIndex, int perceptionIndex);

    // Turns the number of a target into its body of the world in the first upvalue, whose key is the second, or `nil` once the body is gone, and a body into its number.
    static int resolve(lua_State* L);

    template <typename Sense> [[nodiscard]] static Sense& check(lua_State* L);

    static int newSight(lua_State* L);
    static int newHearing(lua_State* L);
    template <typename Sense> static int getPerception(lua_State* L);
    template <typename Sense> static int destroy(lua_State* L);
    template <typename Sense> static int isValid(lua_State* L);
    template <typename Sense> static int getEnabled(lua_State* L);
    template <typename Sense> static int setEnabled(lua_State* L);
    template <typename Sense> static int getRange(lua_State* L);
    template <typename Sense> static int setRange(lua_State* L);
    template <typename Sense> static int getMask(lua_State* L);
    template <typename Sense> static int setMask(lua_State* L);
    template <typename Sense> static int getOccluders(lua_State* L);
    template <typename Sense> static int setOccluders(lua_State* L);
    static int getAngle(lua_State* L);
    static int setAngle(lua_State* L);
    static int getLoseRange(lua_State* L);
    static int setLoseRange(lua_State* L);
    static int getEye(lua_State* L);
    static int setEye(lua_State* L);
    static int getForward(lua_State* L);
    static int setForward(lua_State* L);
    static int getVisible(lua_State* L);
    static int debugLines(lua_State* L);
    static int getEar(lua_State* L);
    static int setEar(lua_State* L);
    static int getOcclusion(lua_State* L);
    static int setOcclusion(lua_State* L);
};

} // namespace haylen::lua::physics3d
