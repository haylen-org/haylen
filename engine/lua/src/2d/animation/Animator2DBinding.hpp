#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::Animator2D> {
    static constexpr const char* kName = "haylen.Animator2D";
    using Storage = haylen::animation2d::Animator2D;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `Animator2D` class of `haylen.animation2d`, the handle of the `animator2d` component of a 2D node: the clip of its skeleton it plays by name with its time, speed and loop mode, its layers with their weights and fades, the blend node of a plugin that sets those weights with its parameter, its skeleton with the pose it plays on, its skeleton modifiers with their weights and fades, and listeners with owners for its events.
class Animator2DBinding final {
  public:
    static void install(lua_State* L);

    // Returns the handle of an animator component with `animator(component)`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kLayerFields{"clip", "mode", "weight", "mask", "loop", "speed", "sync", "holding"};
    static constexpr std::array<std::string_view, 1> kTargetFields{"layer"};
    static constexpr std::array<std::string_view, 2> kBlendFields{"node", "layers"};
    static constexpr std::array<std::string_view, 2> kModifierFields{"weight", "target"};

    [[nodiscard]] static haylen::animation2d::Animator2D& check(lua_State* L);

    static int valid(lua_State* L);
    static int getClip(lua_State* L);
    static int setClip(lua_State* L);
    static int playing(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int getSpeed(lua_State* L);
    static int setSpeed(lua_State* L);
    static int getPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int getHolding(lua_State* L);
    static int setHolding(lua_State* L);
    static int getLoop(lua_State* L);
    static int setLoop(lua_State* L);
    static int finished(lua_State* L);
    static int elapsed(lua_State* L);
    static int getSkeleton(lua_State* L);
    static int setSkeleton(lua_State* L);
    static int pose(lua_State* L);
    static int addLayer(lua_State* L);
    static int removeLayer(lua_State* L);
    static int layers(lua_State* L);
    static int layerWeight(lua_State* L);
    static int fadeSpeed(lua_State* L);
    static int fadeLayer(lua_State* L);
    static int getBlend(lua_State* L);
    static int setBlend(lua_State* L);
    static int getBlendParameter(lua_State* L);
    static int setBlendParameter(lua_State* L);
    static int addModifier(lua_State* L);
    [[nodiscard]] static std::shared_ptr<haylen::animation2d::SkeletonModifier2D> makeModifier(lua_State* L, int index);
    static int removeModifier(lua_State* L);
    static int modifier(lua_State* L);
    static int modifiers(lua_State* L);
    static int modifierWeight(lua_State* L);
    static int fadeModifier(lua_State* L);
    static int on(lua_State* L);

    // Plays a state graph on the animator of `graph:newPlayer(animator, {layer})`, or on its layer of the name.
    [[nodiscard]] static std::shared_ptr<haylen::animation::StateGraphPlayer::Target> makeTarget(lua_State* L, int object, int options);
};

} // namespace haylen::lua::animation2d
