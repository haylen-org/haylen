#include "2d/animation/Animator2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/animation/Pose2DBinding.hpp"
#include "2d/animation/Skeleton2DBinding.hpp"
#include "2d/animation/SkeletonModifier2DBinding.hpp"
#include "animation/AnimationEvents.hpp"
#include "animation/BoneWeights.hpp"
#include "animation/StateGraphBinding.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/SkeletonModifiers2D.hpp"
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

namespace haylen::lua::animation2d {

using haylen::animation2d::Animator2D;

void Animator2DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "animator2d", &lua::Binding::native<&create>);
    lua::ClassBuilder<Animator2D>(L).property("valid", &lua::Binding::native<&valid>).property("clip", &lua::Binding::native<&getClip>, &lua::Binding::native<&setClip>).property("playing", &lua::Binding::native<&playing>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).property("paused", &lua::Binding::native<&getPaused>, &lua::Binding::native<&setPaused>).property("holding", &lua::Binding::native<&getHolding>, &lua::Binding::native<&setHolding>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("finished", &lua::Binding::native<&finished>).property("elapsed", &lua::Binding::native<&elapsed>).property("skeleton", &lua::Binding::native<&getSkeleton>, &lua::Binding::native<&setSkeleton>).property("pose", &lua::Binding::native<&pose>).property("layers", &lua::Binding::native<&layers>).function("addLayer", &lua::Binding::native<&addLayer>).function("removeLayer", &lua::Binding::native<&removeLayer>).function("layerWeight", &lua::Binding::native<&layerWeight>).function("fadeSpeed", &lua::Binding::native<&fadeSpeed>).function("fadeLayer", &lua::Binding::native<&fadeLayer>).property("blend", &lua::Binding::native<&getBlend>, &lua::Binding::native<&setBlend>).property("blendParameter", &lua::Binding::native<&getBlendParameter>, &lua::Binding::native<&setBlendParameter>).function("addModifier", &lua::Binding::native<&addModifier>).function("removeModifier", &lua::Binding::native<&removeModifier>).function("modifier", &lua::Binding::native<&modifier>).property("modifiers", &lua::Binding::native<&modifiers>).function("modifierWeight", &lua::Binding::native<&modifierWeight>).function("fadeModifier", &lua::Binding::native<&fadeModifier>).function("on", &lua::Binding::native<&on>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Animator2D>>).install();
    lua::animation::StateGraphBinding::addTarget(L, lua::Type<Animator2D>::kName, &makeTarget);
    lua::SnapshotSubjects::add<Animator2D>(L);
}

int Animator2DBinding::create(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Userdata::emplace<Animator2D>(L, Animator2D(component));
    return 1;
}

Animator2D& Animator2DBinding::check(lua_State* L) {
    return lua::Userdata::check<Animator2D>(L, 1);
}

int Animator2DBinding::valid(lua_State* L) {
    lua::Stack::push(L, check(L).isValid());
    return 1;
}

int Animator2DBinding::getClip(lua_State* L) {
    const std::string& clip = check(L).getClip();
    if (clip.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, clip);
    return 1;
}

int Animator2DBinding::setClip(lua_State* L) {
    Animator2D& animator = check(L);
    animator.setClip(lua_isnil(L, 3) ? std::string_view() : lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

int Animator2DBinding::playing(lua_State* L) {
    lua::Stack::push(L, check(L).isPlaying());
    return 1;
}

int Animator2DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int Animator2DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<float>(L, 3));
    return 0;
}

int Animator2DBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getSpeed());
    return 1;
}

int Animator2DBinding::setSpeed(lua_State* L) {
    check(L).setSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int Animator2DBinding::getPaused(lua_State* L) {
    lua::Stack::push(L, check(L).isPaused());
    return 1;
}

int Animator2DBinding::setPaused(lua_State* L) {
    check(L).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Animator2DBinding::getHolding(lua_State* L) {
    lua::Stack::push(L, check(L).isHolding());
    return 1;
}

int Animator2DBinding::setHolding(lua_State* L) {
    check(L).setHolding(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Animator2DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int Animator2DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation::Loop>(L, 3));
    return 0;
}

int Animator2DBinding::elapsed(lua_State* L) {
    lua::Stack::push(L, check(L).getElapsed());
    return 1;
}

int Animator2DBinding::finished(lua_State* L) {
    lua::Stack::push(L, check(L).isFinished());
    return 1;
}

int Animator2DBinding::getSkeleton(lua_State* L) {
    const std::shared_ptr<const haylen::animation2d::Skeleton2D>& skeleton = check(L).getSkeleton();
    if (!skeleton) {
        lua_pushnil(L);
        return 1;
    }

    Skeleton2DBinding::push(L, std::const_pointer_cast<haylen::animation2d::Skeleton2D>(skeleton));
    return 1;
}

int Animator2DBinding::setSkeleton(lua_State* L) {
    Animator2D& animator = check(L);
    animator.setSkeleton(lua_isnil(L, 3) ? nullptr : lua::Userdata::checkShared<haylen::animation2d::Skeleton2D>(L, 3));
    return 0;
}

// The pose is the one the animator plays on, so reading its bones reads the last update, and a new skeleton gives the animator another pose.
int Animator2DBinding::pose(lua_State* L) {
    const std::shared_ptr<haylen::animation2d::Pose2D>& played = check(L).getPose();
    if (!played) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::animation2d::Pose2D>(L, played);
    return 1;
}

// Adds a layer with `addLayer(name, {clip, mode, weight, mask, loop, speed, sync, holding})`, whose mask holds the weights of bones by their names.
int Animator2DBinding::addLayer(lua_State* L) {
    Animator2D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kLayerFields});
    Animator2D::Layer layer;
    lua_getfield(L, 3, "clip");
    if (lua_type(L, -1) != LUA_TSTRING) {
        throw std::invalid_argument("A layer of an animator plays a clip, so its option \"clip\" names a clip of the skeleton of the animator.");
    }
    layer.clip = lua::Stack::read<std::string>(L, -1);
    lua_pop(L, 1);

    fields.read("mode", layer.mode);
    fields.read("weight", layer.weight);
    fields.read("loop", layer.loop);
    fields.read("speed", layer.speed);
    fields.read("sync", layer.sync);
    fields.read("holding", layer.holding);
    lua_getfield(L, 3, "mask");
    if (!lua_isnil(L, -1)) {
        layer.mask = lua::animation::BoneWeights::read(L, -1);
    }
    lua_pop(L, 1);

    animator.addLayer(name, layer);
    return 0;
}

int Animator2DBinding::removeLayer(lua_State* L) {
    check(L).removeLayer(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int Animator2DBinding::layers(lua_State* L) {
    const std::vector<std::string> names = check(L).getLayers();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Animator2DBinding::getBlend(lua_State* L) {
    const std::optional<Animator2D::Blend>& blend = check(L).getBlend();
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
int Animator2DBinding::setBlend(lua_State* L) {
    Animator2D& animator = check(L);
    if (lua_isnil(L, 3)) {
        animator.setBlend(std::nullopt);
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kBlendFields});
    Animator2D::Blend blend;
    fields.read("node", blend.node);
    fields.read("layers", blend.layers);
    animator.setBlend(std::move(blend));
    return 0;
}

int Animator2DBinding::getBlendParameter(lua_State* L) {
    lua::Stack::push(L, check(L).getBlendParameter());
    return 1;
}

int Animator2DBinding::setBlendParameter(lua_State* L) {
    check(L).setBlendParameter(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Animator2DBinding::layerWeight(lua_State* L) {
    lua::Stack::push(L, check(L).getLayerWeight(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Moves the speed with `fadeSpeed(speed[, seconds])`, at once without seconds.
int Animator2DBinding::fadeSpeed(lua_State* L) {
    Animator2D& animator = check(L);
    const float speed = lua::Stack::read<float>(L, 2);
    const float seconds = lua_isnoneornil(L, 3) ? 0.0F : lua::Stack::read<float>(L, 3);
    animator.fadeSpeed(speed, seconds);
    return 0;
}

// Moves the weight of a layer with `fadeLayer(name, weight[, seconds])`, at once without seconds.
int Animator2DBinding::fadeLayer(lua_State* L) {
    Animator2D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const float weight = lua::Stack::read<float>(L, 3);
    const float seconds = lua_isnoneornil(L, 4) ? 0.0F : lua::Stack::read<float>(L, 4);
    animator.fadeLayer(name, weight, seconds);
    return 0;
}

// Adds a skeleton modifier with `addModifier(name, description[, {weight, target}])`, which the kind that the `kind` of the description names makes, or a modifier that an animator held before, and returns it.
int Animator2DBinding::addModifier(lua_State* L) {
    Animator2D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const bool given = lua::Userdata::test<haylen::animation2d::SkeletonModifier2D>(L, 3) != nullptr;
    if (!given) {
        luaL_checktype(L, 3, LUA_TTABLE);
    }

    const std::optional<lua::Options> fields = lua::Options::find(L, 4, {kModifierFields});
    float weight = 1.0F;
    std::optional<haylen::animation2d::SkeletonModifier2D::Target> target;
    if (fields) {
        fields->read("weight", weight);
        if (fields->push("target")) {
            target = SkeletonModifier2DBinding::readTarget(L, -1);
            lua_pop(L, 1);
        }
    }

    // A modifier that was made before keeps its target unless the options name one.
    std::shared_ptr<haylen::animation2d::SkeletonModifier2D> made = given ? lua::Userdata::checkShared<haylen::animation2d::SkeletonModifier2D>(L, 3) : makeModifier(L, 3);
    if (target || !given) {
        made->setTarget(target.value_or(haylen::animation2d::SkeletonModifier2D::Target{}));
    }

    animator.addModifier(name, made, weight);
    lua::Stack::push(L, std::move(made));
    return 1;
}

// Makes a modifier from the description at the index by the kind that its `kind` names.
std::shared_ptr<haylen::animation2d::SkeletonModifier2D> Animator2DBinding::makeModifier(lua_State* L, int index) {
    const haylen::core::Json description = lua::JsonConverter::read(L, index);
    const haylen::core::JsonReader reader = haylen::core::JsonReader::fromTable(description, "animator:addModifier");
    const haylen::animation2d::SkeletonModifiers2D& kinds = lua::Runtime::getEngine(L).getService<haylen::animation2d::Animation2DPlugin>().getSkeletonModifiers();
    return kinds.make(reader);
}

int Animator2DBinding::removeModifier(lua_State* L) {
    check(L).removeModifier(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int Animator2DBinding::modifier(lua_State* L) {
    lua::Stack::push(L, check(L).findModifier(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animator2DBinding::modifiers(lua_State* L) {
    const std::vector<std::string> names = check(L).getModifiers();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Animator2DBinding::modifierWeight(lua_State* L) {
    lua::Stack::push(L, check(L).getModifierWeight(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Moves the weight of a modifier with `fadeModifier(name, weight[, seconds])`, at once without seconds.
int Animator2DBinding::fadeModifier(lua_State* L) {
    Animator2D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const float weight = lua::Stack::read<float>(L, 3);
    const float seconds = lua_isnoneornil(L, 4) ? 0.0F : lua::Stack::read<float>(L, 4);
    animator.fadeModifier(name, weight, seconds);
    return 0;
}

// Listens with `on('event' or 'complete', listener, {owner})`, called with the table of every event the clips pass and of the end of a clip that plays once. A listener ends with its owner, and without one it takes the default owner.
int Animator2DBinding::on(lua_State* L) {
    using Kind = lua::animation::AnimationEvents::Kind;
    Animator2D& animator = check(L);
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

std::shared_ptr<haylen::animation::StateGraphPlayer::Target> Animator2DBinding::makeTarget(lua_State* L, int object, int options) {
    std::string layer;
    if (!lua_isnoneornil(L, options)) {
        luaL_checktype(L, options, LUA_TTABLE);
        const lua::Options fields(L, options, {kTargetFields});
        fields.read("layer", layer);
    }

    return std::make_shared<Animator2D::StateGraphTarget>(lua::Userdata::check<Animator2D>(L, object), std::move(layer));
}

} // namespace haylen::lua::animation2d
