#include "3d/animation/Animator3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/animation/Clip3DBinding.hpp"
#include "3d/animation/ClipPlayer3DBinding.hpp"
#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation3d {

using haylen::animation3d::Animator3D;
using haylen::animation3d::Clip3D;

void Animator3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Animator3D>(L).property("valid", &lua::Binding::native<&valid>).property("clip", &lua::Binding::native<&getClip>, &lua::Binding::native<&setClip>).property("playing", &lua::Binding::native<&playing>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("speed", &lua::Binding::native<&getSpeed>, &lua::Binding::native<&setSpeed>).property("paused", &lua::Binding::native<&getPaused>, &lua::Binding::native<&setPaused>).property("loop", &lua::Binding::native<&getLoop>, &lua::Binding::native<&setLoop>).property("finished", &lua::Binding::native<&finished>).property("skeleton", &lua::Binding::native<&getSkeleton>, &lua::Binding::native<&setSkeleton>).property("clips", &lua::Binding::native<&clips>).function("addClip", &lua::Binding::native<&addClip>).function("removeClip", &lua::Binding::native<&removeClip>).property("layers", &lua::Binding::native<&layers>).function("addLayer", &lua::Binding::native<&addLayer>).function("removeLayer", &lua::Binding::native<&removeLayer>).function("layerWeight", &lua::Binding::native<&layerWeight>).function("fadeLayer", &lua::Binding::native<&fadeLayer>).function("value", &lua::Binding::native<&value>).function("modelMatrix", &lua::Binding::native<&modelMatrix>).function("on", &lua::Binding::native<&on>).meta("__eq", &lua::Userdata::equal<Animator3D>).install();
}

int Animator3DBinding::create(lua_State* L) {
    const haylen::nodes3d::Component3D& component = lua::Userdata::check<haylen::nodes3d::Component3D>(L, 1);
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

int Animator3DBinding::getLoop(lua_State* L) {
    lua::Stack::push(L, check(L).getLoop());
    return 1;
}

int Animator3DBinding::setLoop(lua_State* L) {
    check(L).setLoop(lua::Stack::read<haylen::animation3d::ClipPlayer3D::Loop>(L, 3));
    return 0;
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

// Adds a layer with `addLayer(name, {clip, mode, weight, mask, loop, speed})`, whose mask holds the weights of bones by their names.
int Animator3DBinding::addLayer(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    animator.addLayer(name, readLayer(L, 3));
    return 0;
}

Animator3D::Layer Animator3DBinding::readLayer(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kLayerFields});
    Animator3D::Layer layer;
    lua_getfield(L, index, "clip");
    if (lua_type(L, -1) != LUA_TSTRING) {
        throw std::invalid_argument("A layer of an animator plays a clip, so its option \"clip\" names a clip of the animator.");
    }
    layer.clip = lua::Stack::read<std::string>(L, -1);
    lua_pop(L, 1);

    lua::Table::readField(L, index, "mode", layer.mode);
    lua::Table::readField(L, index, "weight", layer.weight);
    lua::Table::readField(L, index, "loop", layer.loop);
    lua::Table::readField(L, index, "speed", layer.speed);
    lua_getfield(L, index, "mask");
    const int mask = lua_gettop(L);
    if (!lua_isnil(L, mask)) {
        if (!lua_istable(L, mask)) {
            throw std::invalid_argument(kMaskError);
        }

        lua_pushnil(L);
        while (lua_next(L, mask) != 0) {
            if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TNUMBER) {
                throw std::invalid_argument(kMaskError);
            }

            layer.mask.emplace(lua::Stack::read<std::string>(L, -2), lua::Stack::read<float>(L, -1));
            lua_pop(L, 1);
        }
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

int Animator3DBinding::on(lua_State* L) {
    Animator3D& animator = check(L);
    const std::string_view event = lua::Stack::read<std::string_view>(L, 2);
    if (event != "event" && event != "complete") {
        return luaL_error(L, "Unknown animator event \"%s\". Animators report \"event\" and \"complete\".", std::string(event).c_str());
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    haylen::core::Connection connection;
    if (event == "event") {
        // clang-format off
        connection = animator.onEvent([function = listener.function, main](const Clip3D::Event& fired) {
            ClipPlayer3DBinding::notify(*function, main, &fired);
        }, {.owner = listener.lifetime});
        // clang-format on
    } else {
        // clang-format off
        connection = animator.onComplete([function = listener.function, main] {
            ClipPlayer3DBinding::notify(*function, main, nullptr);
        }, {.owner = listener.lifetime});
        // clang-format on
    }

    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

} // namespace haylen::lua::animation3d
