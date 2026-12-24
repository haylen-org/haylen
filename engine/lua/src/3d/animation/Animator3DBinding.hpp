#pragma once

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation3d::Animator3D> {
    static constexpr const char* kName = "haylen.Animator3D";
    using Storage = haylen::animation3d::Animator3D;
};

} // namespace haylen::lua

namespace haylen::lua::animation3d {

// Installs the `Animator3D` class of `haylen.animation3d`, the handle of the `animator3d` component of a 3D node: its clips, the clip it plays by name with its time, speed and loop mode, its layers with their weights and fades, the script nodes that weigh its layers from a Lua function, the blend node of a plugin that sets those weights with its parameter, its skeleton with the model matrices of its pose, its skeleton modifiers with their weights and fades, the values of its tracks, and listeners with owners for its events.
class Animator3DBinding final {
  public:
    static void install(lua_State* L);

    // Returns the handle of an animator component with `animator(component)`.
    static int create(lua_State* L);

  private:
    // The Lua side of a script node: its function, held through its owner, and the animator handle that the function receives.
    struct ScriptCall {
        std::string name;
        std::shared_ptr<lua::Owners::Function> function;
        lua::Reference animator;
        lua_State* main = nullptr;
    };

    static constexpr std::array<std::string_view, 7> kCrossfadeFields{"seconds", "curve", "sync", "elapsed", "time", "from", "fromTime"};
    static constexpr std::array<std::string_view, 8> kLayerFields{"clip", "mode", "weight", "mask", "loop", "speed", "sync", "holding"};
    static constexpr std::array<std::string_view, 2> kScriptNodeFields{"inputs", "evaluate"};
    static constexpr std::array<std::string_view, 2> kBlendFields{"node", "layers"};
    static constexpr std::array<std::string_view, 4> kRootMotionFields{"bone", "vertical", "rotation", "moveNode"};
    static constexpr std::array<std::string_view, 2> kModifierFields{"weight", "target"};

    [[nodiscard]] static haylen::animation3d::Animator3D& check(lua_State* L);

    static int valid(lua_State* L);
    static int getClip(lua_State* L);
    static int setClip(lua_State* L);
    static int crossfade(lua_State* L);
    static int crossfading(lua_State* L);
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
    static int clips(lua_State* L);
    static int addClip(lua_State* L);
    static int removeClip(lua_State* L);
    static int addLayer(lua_State* L);
    static int removeLayer(lua_State* L);
    static int layers(lua_State* L);
    static int layerWeight(lua_State* L);
    static int fadeLayer(lua_State* L);
    static int fadeSpeed(lua_State* L);
    static int getBlend(lua_State* L);
    static int setBlend(lua_State* L);
    static int getBlendParameter(lua_State* L);
    static int setBlendParameter(lua_State* L);
    static int getRootMotion(lua_State* L);
    static int setRootMotion(lua_State* L);
    static int rootDelta(lua_State* L);
    [[nodiscard]] static haylen::animation3d::Animator3D::Layer readLayer(lua_State* L, int index);
    static int addScriptNode(lua_State* L);
    static void runNode(const ScriptCall& call, float deltaSeconds, std::span<float> weights);
    static void evaluate(const ScriptCall& call, float deltaSeconds, std::span<float> weights);
    [[nodiscard]] static bool readWeights(lua_State* L, int index, std::span<float> weights);
    static int addModifier(lua_State* L);
    [[nodiscard]] static std::shared_ptr<haylen::animation3d::SkeletonModifier3D> makeModifier(lua_State* L, int index);
    static int removeModifier(lua_State* L);
    static int modifier(lua_State* L);
    static int modifiers(lua_State* L);
    static int modifierWeight(lua_State* L);
    static int fadeModifier(lua_State* L);
    static int value(lua_State* L);
    static int modelMatrix(lua_State* L);
    static int morphWeights(lua_State* L);
    static int on(lua_State* L);

    // Plays a state graph on the animator of `graph:newPlayer(animator)`.
    [[nodiscard]] static std::shared_ptr<haylen::animation::StateGraphPlayer::Target> makeTarget(lua_State* L, int object, int options);
};

} // namespace haylen::lua::animation3d
