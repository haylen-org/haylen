#include "3d/animation/Animator3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/animation/Clip3DBinding.hpp"
#include "3d/animation/ClipPlayer3DBinding.hpp"
#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/animation/SkeletonModifier3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "animation/AnimationEvents.hpp"
#include "animation/BoneWeights.hpp"
#include "animation/StateGraphBinding.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/ScriptNode3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::Animator3D;
using haylen::animation3d::Clip3D;

void Animator3DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "animator3d", &lua::Binding::native<&create>);
    lua::ClassBuilder<Animator3D>(L).property("valid", &lua::Binding::native<&valid>).property("clip", &lua::Binding::native<&getClip>, &lua::Binding::native<&setClip>).function("crossfade", &lua::Binding::native<&crossfade>).property("crossfading", &lua::Binding::native<&crossfading>).property("playing", &lua::Binding::native<&playing>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).function("fadeSpeed", &lua::Binding::native<&fadeSpeed>).property("paused", &lua::Binding::native<&getPaused>, &lua::Binding::native<&setPaused>).property("holding", &lua::Binding::native<&getHolding>, &lua::Binding::native<&setHolding>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("finished", &lua::Binding::native<&finished>).property("elapsed", &lua::Binding::native<&elapsed>).property("skeleton", &lua::Binding::native<&getSkeleton>, &lua::Binding::native<&setSkeleton>).property("clips", &lua::Binding::native<&clips>).function("addClip", &lua::Binding::native<&addClip>).function("removeClip", &lua::Binding::native<&removeClip>).property("layers", &lua::Binding::native<&layers>).function("addLayer", &lua::Binding::native<&addLayer>).function("removeLayer", &lua::Binding::native<&removeLayer>).function("layerWeight", &lua::Binding::native<&layerWeight>).function("fadeLayer", &lua::Binding::native<&fadeLayer>).property("blend", &lua::Binding::native<&getBlend>, &lua::Binding::native<&setBlend>).property("blendParameter", &lua::Binding::native<&getBlendParameter>, &lua::Binding::native<&setBlendParameter>).property("rootMotion", &lua::Binding::native<&getRootMotion>, &lua::Binding::native<&setRootMotion>).property("rootDelta", &lua::Binding::native<&rootDelta>).function("addScriptNode", &lua::Binding::native<&addScriptNode>).function("addModifier", &lua::Binding::native<&addModifier>).function("removeModifier", &lua::Binding::native<&removeModifier>).function("modifier", &lua::Binding::native<&modifier>).property("modifiers", &lua::Binding::native<&modifiers>).function("modifierWeight", &lua::Binding::native<&modifierWeight>).function("fadeModifier", &lua::Binding::native<&fadeModifier>).function("value", &lua::Binding::native<&value>).function("modelMatrix", &lua::Binding::native<&modelMatrix>).function("morphWeights", &lua::Binding::native<&morphWeights>).function("on", &lua::Binding::native<&on>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Animator3D>>).install();
    lua::SnapshotSubjects::add<Animator3D>(L);
    lua::animation::StateGraphBinding::addTarget(L, lua::Type<Animator3D>::kName, &makeTarget);
}

int Animator3DBinding::create(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Userdata::emplace<Animator3D>(L, Animator3D(component));
    return 1;
}

Animator3D& Animator3DBinding::check(lua_State* L) {
    return lua::Userdata::check<Animator3D>(L, 1);
}

int Animator3DBinding::valid(lua_State* L) {
    lua::Stack::push(L, check(L).isValid());
    return 1;
}

int Animator3DBinding::getClip(lua_State* L) {
    const std::string& clip = check(L).getClip();
    if (clip.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, clip);
    return 1;
}

int Animator3DBinding::setClip(lua_State* L) {
    Animator3D& animator = check(L);
    animator.setClip(lua_isnil(L, 3) ? std::string_view() : lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

// Plays a clip with `crossfade(clip[, {seconds, curve, sync, elapsed, time, from, fromTime}])` while the clip that plays, or the clip of `from`, fades out.
int Animator3DBinding::crossfade(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view clip = lua::Stack::read<std::string_view>(L, 2);
    Animator3D::Crossfade with;
    std::string from;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kCrossfadeFields})) {
        fields->read("seconds", with.seconds);
        fields->read("curve", with.curve);
        fields->read("sync", with.sync);
        fields->read("elapsed", with.elapsed);
        fields->read("time", with.time);
        fields->read("from", from);
        fields->read("fromTime", with.fromTime);
    }

    with.from = from;
    animator.crossfade(clip, with);
    return 0;
}

int Animator3DBinding::crossfading(lua_State* L) {
    lua::Stack::push(L, check(L).isCrossfading());
    return 1;
}

int Animator3DBinding::playing(lua_State* L) {
    lua::Stack::push(L, check(L).isPlaying());
    return 1;
}

int Animator3DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int Animator3DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<float>(L, 3));
    return 0;
}

int Animator3DBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getSpeed());
    return 1;
}

int Animator3DBinding::setSpeed(lua_State* L) {
    check(L).setSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int Animator3DBinding::getPaused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int Animator3DBinding::setPaused(lua_State* L) {
    check(L).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Animator3DBinding::getHolding(lua_State* L) {
    lua::Stack::push(L, check(L).isHolding());
    return 1;
}

int Animator3DBinding::setHolding(lua_State* L) {
    check(L).setHolding(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Animator3DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int Animator3DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation::Loop>(L, 3));
    return 0;
}

int Animator3DBinding::elapsed(lua_State* L) {
    lua::Stack::push(L, check(L).getElapsed());
    return 1;
}

int Animator3DBinding::finished(lua_State* L) {
    lua::Stack::push(L, check(L).isFinished());
    return 1;
}

int Animator3DBinding::getSkeleton(lua_State* L) {
    const std::shared_ptr<const haylen::animation3d::Skeleton3D>& skeleton = check(L).getSkeleton();
    if (!skeleton) {
        lua_pushnil(L);
        return 1;
    }

    Skeleton3DBinding::push(L, skeleton);
    return 1;
}

int Animator3DBinding::setSkeleton(lua_State* L) {
    Animator3D& animator = check(L);
    animator.setSkeleton(lua_isnil(L, 3) ? nullptr : Skeleton3DBinding::checkSkeleton(L, 3));
    return 0;
}

int Animator3DBinding::clips(lua_State* L) {
    const auto& held = check(L).getClips();
    lua_createtable(L, static_cast<int>(held.size()), 0);
    for (std::size_t index = 0; index < held.size(); ++index) {
        Clip3DBinding::push(L, held[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Animator3DBinding::addClip(lua_State* L) {
    Animator3D& animator = check(L);
    animator.addClip(Clip3DBinding::check(L, 2));
    return 0;
}

int Animator3DBinding::removeClip(lua_State* L) {
    check(L).removeClip(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

// Adds a layer with `addLayer(name, {clip, mode, weight, mask, loop, speed, sync, holding})`, whose mask holds the weights of bones by their names.
int Animator3DBinding::addLayer(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    animator.addLayer(name, readLayer(L, 3));
    return 0;
}

Animator3D::Layer Animator3DBinding::readLayer(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLayerFields});
    Animator3D::Layer layer;
    lua_getfield(L, index, "clip");
    if (lua_type(L, -1) != LUA_TSTRING) {
        throw std::invalid_argument("A layer of an animator plays a clip, so its option \"clip\" names a clip of the animator.");
    }
    layer.clip = lua::Stack::read<std::string>(L, -1);
    lua_pop(L, 1);

    fields.read("mode", layer.mode);
    fields.read("weight", layer.weight);
    fields.read("loop", layer.loop);
    fields.read("speed", layer.speed);
    fields.read("sync", layer.sync);
    fields.read("holding", layer.holding);
    lua_getfield(L, index, "mask");
    if (!lua_isnil(L, -1)) {
        layer.mask = lua::animation::BoneWeights::read(L, -1);
    }
    lua_pop(L, 1);

    return layer;
}

int Animator3DBinding::removeLayer(lua_State* L) {
    check(L).removeLayer(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int Animator3DBinding::layers(lua_State* L) {
    const std::vector<std::string> names = check(L).getLayers();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Animator3DBinding::layerWeight(lua_State* L) {
    lua::Stack::push(L, check(L).getLayerWeight(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Moves the weight of a layer with `fadeLayer(name, weight[, seconds])`, at once without seconds.
int Animator3DBinding::fadeLayer(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const float weight = lua::Stack::read<float>(L, 3);
    const float seconds = lua_isnoneornil(L, 4) ? 0.0F : lua::Stack::read<float>(L, 4);
    animator.fadeLayer(name, weight, seconds);
    return 0;
}

// Moves the speed with `fadeSpeed(speed[, seconds])`, at once without seconds.
int Animator3DBinding::fadeSpeed(lua_State* L) {
    Animator3D& animator = check(L);
    const float speed = lua::Stack::read<float>(L, 2);
    const float seconds = lua_isnoneornil(L, 3) ? 0.0F : lua::Stack::read<float>(L, 3);
    animator.fadeSpeed(speed, seconds);
    return 0;
}

int Animator3DBinding::getBlend(lua_State* L) {
    const std::optional<Animator3D::Blend>& blend = check(L).getBlend();
    if (!blend) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, blend->node);
    lua_setfield(L, -2, "node");
    lua::Stack::push(L, blend->layers);
    lua_setfield(L, -2, "layers");
    return 1;
}

// Takes a table with the name of a blend node and the names of the layers it blends, or nil to take the blend away.
int Animator3DBinding::setBlend(lua_State* L) {
    Animator3D& animator = check(L);
    if (lua_isnil(L, 3)) {
        animator.setBlend(std::nullopt);
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kBlendFields});
    Animator3D::Blend blend;
    fields.read("node", blend.node);
    fields.read("layers", blend.layers);
    animator.setBlend(std::move(blend));
    return 0;
}

int Animator3DBinding::getBlendParameter(lua_State* L) {
    lua::Stack::push(L, check(L).getBlendParameter());
    return 1;
}

int Animator3DBinding::setBlendParameter(lua_State* L) {
    check(L).setBlendParameter(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Animator3DBinding::getRootMotion(lua_State* L) {
    const std::optional<Animator3D::RootMotion>& rootMotion = check(L).getRootMotion();
    if (!rootMotion) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, rootMotion->bone);
    lua_setfield(L, -2, "bone");
    lua::Stack::push(L, rootMotion->vertical);
    lua_setfield(L, -2, "vertical");
    lua::Stack::push(L, rootMotion->rotation);
    lua_setfield(L, -2, "rotation");
    lua::Stack::push(L, rootMotion->moveNode);
    lua_setfield(L, -2, "moveNode");
    return 1;
}

// Takes a table with the name of the root bone and how its motion leaves the pose, or nil to leave the motion in the pose.
int Animator3DBinding::setRootMotion(lua_State* L) {
    Animator3D& animator = check(L);
    if (lua_isnil(L, 3)) {
        animator.setRootMotion(std::nullopt);
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kRootMotionFields});
    Animator3D::RootMotion rootMotion;
    fields.read("bone", rootMotion.bone);
    fields.read("vertical", rootMotion.vertical);
    fields.read("rotation", rootMotion.rotation);
    fields.read("moveNode", rootMotion.moveNode);
    animator.setRootMotion(std::move(rootMotion));
    return 0;
}

int Animator3DBinding::rootDelta(lua_State* L) {
    const Animator3D::RootDelta delta = check(L).getRootDelta();
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, delta.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, delta.turn);
    lua_setfield(L, -2, "turn");
    lua::Stack::push(L, delta.seconds);
    lua_setfield(L, -2, "seconds");
    return 1;
}

// The node belongs to the owner of its options, or to the animator handle without one, so its function never outlives every owner.
int Animator3DBinding::addScriptNode(lua_State* L) {
    const Animator3D& animator = check(L);
    std::string name = lua::Stack::read<std::string>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kScriptNodeFields});

    haylen::animation3d::ScriptNode3D node;
    fields.read("inputs", node.inputs);

    // The function stands above every argument, so a call without the options of a listener never reads it as them.
    lua_settop(L, 4);
    lua_getfield(L, 3, "evaluate");
    if (!lua_isfunction(L, -1)) {
        throw std::invalid_argument(std::format("The script node \"{}\" needs the option \"evaluate\", a function that returns its weights.", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 5, 4, 1);
    auto call = std::make_shared<const ScriptCall>(ScriptCall{.name = name, .function = listener.function, .animator = lua::Reference(L, 1), .main = lua::Runtime::getMainThread(L)});
    node.evaluate = [call](float deltaSeconds, std::span<float> weights) { runNode(*call, deltaSeconds, weights); };

    haylen::animation3d::Animation3DPlugin& plugin = lua::Runtime::getEngine(L).getService<haylen::animation3d::Animation3DPlugin>();
    haylen::core::Connection connection = plugin.addScriptNode(animator, std::move(name), std::move(node), listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// A failure of the function or of its result reaches the error screen, and the frame goes on with the weights of the frame before.
void Animator3DBinding::runNode(const ScriptCall& call, float deltaSeconds, std::span<float> weights) {
    lua::Runtime::runReporting(call.main, [&] { evaluate(call, deltaSeconds, weights); });
}

// The weights reach the node only once the whole result reads well, so a wrong result keeps the weights of the frame before.
void Animator3DBinding::evaluate(const ScriptCall& call, float deltaSeconds, std::span<float> weights) {
    lua_State* L = call.main;
    const int top = lua_gettop(L);
    if (!call.function->push(L)) {
        return;
    }

    call.animator.push(L);
    lua::Stack::push(L, deltaSeconds);
    lua::Runtime::protectedCall(L, 2, 1);
    const bool read = readWeights(L, top + 1, weights);
    lua_settop(L, top);
    if (read) {
        return;
    }

    if (weights.size() == 2) {
        throw std::invalid_argument(std::format("The script node \"{}\" returned no weight. Return a list of 2 numbers, one for each input, or one number from 0 to 1, the share of the second input.", call.name));
    }

    throw std::invalid_argument(std::format("The script node \"{}\" returned no weights. Return a list of {} numbers, one for each input.", call.name, weights.size()));
}

bool Animator3DBinding::readWeights(lua_State* L, int index, std::span<float> weights) {
    if (weights.size() == 2 && lua_type(L, index) == LUA_TNUMBER) {
        const float share = lua::Stack::read<float>(L, index);
        if (!(share >= 0.0F && share <= 1.0F)) {
            return false;
        }

        weights[0] = 1.0F - share;
        weights[1] = share;
        return true;
    }

    if (!lua_istable(L, index) || lua_rawlen(L, index) != weights.size()) {
        return false;
    }

    for (std::size_t item = 0; item < weights.size(); ++item) {
        const bool number = lua_rawgeti(L, index, static_cast<lua_Integer>(item + 1)) == LUA_TNUMBER;
        lua_pop(L, 1);
        if (!number) {
            return false;
        }
    }

    for (std::size_t item = 0; item < weights.size(); ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item + 1));
        weights[item] = lua::Stack::read<float>(L, -1);
        lua_pop(L, 1);
    }

    return true;
}

// Adds a skeleton modifier with `addModifier(name, description[, {weight, target}])`, which the kind that the `kind` of the description names makes, or a modifier that another part of the API made, such as the modifier of a ragdoll, and returns it.
int Animator3DBinding::addModifier(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const bool given = lua::Userdata::test<haylen::animation3d::SkeletonModifier3D>(L, 3) != nullptr;
    if (!given) {
        luaL_checktype(L, 3, LUA_TTABLE);
    }

    const std::optional<lua::Options> fields = lua::Options::find(L, 4, {kModifierFields});
    float weight = 1.0F;
    std::optional<haylen::animation3d::SkeletonModifier3D::Target> target;
    if (fields) {
        fields->read("weight", weight);
        if (fields->push("target")) {
            target = SkeletonModifier3DBinding::readTarget(L, -1);
            lua_pop(L, 1);
        }
    }

    // A modifier that another part of the API made keeps its target unless the options name one.
    std::shared_ptr<haylen::animation3d::SkeletonModifier3D> made = given ? lua::Userdata::checkShared<haylen::animation3d::SkeletonModifier3D>(L, 3) : makeModifier(L, 3);
    if (target || !given) {
        made->setTarget(target.value_or(haylen::animation3d::SkeletonModifier3D::Target{}));
    }

    animator.addModifier(name, made, weight);
    lua::Stack::push(L, std::move(made));
    return 1;
}

// Makes a modifier from the description at the index by the kind that its `kind` names.
std::shared_ptr<haylen::animation3d::SkeletonModifier3D> Animator3DBinding::makeModifier(lua_State* L, int index) {
    const haylen::core::Json description = lua::JsonConverter::read(L, index);
    const haylen::core::JsonReader reader = haylen::core::JsonReader::fromTable(description, "animator:addModifier");
    const haylen::animation3d::SkeletonModifiers3D& kinds = lua::Runtime::getEngine(L).getService<haylen::animation3d::Animation3DPlugin>().getSkeletonModifiers();
    return kinds.make(reader);
}

int Animator3DBinding::removeModifier(lua_State* L) {
    check(L).removeModifier(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int Animator3DBinding::modifier(lua_State* L) {
    lua::Stack::push(L, check(L).findModifier(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animator3DBinding::modifiers(lua_State* L) {
    const std::vector<std::string> names = check(L).getModifiers();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Animator3DBinding::modifierWeight(lua_State* L) {
    lua::Stack::push(L, check(L).getModifierWeight(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Moves the weight of a modifier with `fadeModifier(name, weight[, seconds])`, at once without seconds.
int Animator3DBinding::fadeModifier(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const float weight = lua::Stack::read<float>(L, 3);
    const float seconds = lua_isnoneornil(L, 4) ? 0.0F : lua::Stack::read<float>(L, 4);
    animator.fadeModifier(name, weight, seconds);
    return 0;
}

int Animator3DBinding::value(lua_State* L) {
    const Animator3D& animator = check(L);
    const std::shared_ptr<const Clip3D> clip = animator.getPlayingClip();
    if (!clip) {
        lua_pushnil(L);
        return 1;
    }

    ClipPlayer3DBinding::pushValue(L, *clip, animator.getValues(), lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<std::string_view>(L, 3));
    return 1;
}

int Animator3DBinding::modelMatrix(lua_State* L) {
    const Animator3D& animator = check(L);
    const haylen::animation3d::Pose3D* pose = animator.getPose();
    if (pose == nullptr) {
        throw std::invalid_argument("The animator has no skeleton, so it has no pose. Give it one with \"skeleton\" first.");
    }

    lua::Stack::push(L, pose->getModelMatrices()[Skeleton3DBinding::readBone(L, 2, pose->getSkeleton())]);
    return 1;
}

// Reads the weights of the morph targets of a node of the subtree with `morphWeights(node)`, as a list that is empty for a node that no track of weights keys.
int Animator3DBinding::morphWeights(lua_State* L) {
    const Animator3D& animator = check(L);
    const std::span<const float> weights = animator.getMorphWeights(lua::Userdata::check<haylen::nodes3d::Node3D>(L, 2));
    lua_createtable(L, static_cast<int>(weights.size()), 0);
    for (std::size_t index = 0; index < weights.size(); ++index) {
        lua::Stack::push(L, weights[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Listens with `on('event' or 'complete', listener, {owner})`, called with the table of every event the clip passes and of the end of a clip that plays once. A listener ends with its owner, and without one it takes the default owner.
int Animator3DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    Animator3D& animator = check(L);
    static constexpr std::array<Kind, 2> kKinds{Kind::Event, Kind::Complete};
    const Kind kind = lua::animation::AnimationEvents::readKind(L, "animator", kKinds);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    auto slot = [function = listener.function, main](const haylen::animation::Event& fired) {
        lua::animation::AnimationEvents::notify(*function, main, {.name = fired.name, .time = fired.time, .data = &fired.data});
    };
    // clang-format on
    haylen::core::Connection connection = kind == Kind::Event ? animator.onEvent(slot, {.owner = listener.lifetime}) : animator.onComplete(slot, {.owner = listener.lifetime});
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

std::shared_ptr<haylen::animation::StateGraphPlayer::Target> Animator3DBinding::makeTarget(lua_State* L, int object, int) {
    return std::make_shared<Animator3D::StateGraphTarget>(lua::Userdata::check<Animator3D>(L, object));
}

} // namespace haylen::lua::animation3d
