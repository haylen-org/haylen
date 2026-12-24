#include "3d/particles/ParticleEmitter3DBinding.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include "3d/particles/ParticleMethods3D.hpp"
#include "3d/particles/ParticleOptions3D.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::ParticleEmitter3D;

// A burst is an effect that a rollback cannot take back, so the steps that the snapshots play again hold it, as the audio holds the sounds that start in them.
int ParticleEmitter3DBinding::burst(lua_State* L) {
    ParticleEmitter3D& emitter = lua::Userdata::check<ParticleEmitter3D>(L, 1);
    const auto count = lua::Stack::read<std::size_t>(L, 2);
    if (!lua::Runtime::getEngine(L).getSnapshots().isResimulating()) {
        emitter.burst(count);
    }

    return 0;
}

int ParticleEmitter3DBinding::configure(lua_State* L) {
    ParticleEmitter3D& emitter = lua::Userdata::check<ParticleEmitter3D>(L, 1);
    emitter.setConfig(ParticleOptions3D::readConfig(L, 2, emitter.getConfig()));
    return 0;
}

int ParticleEmitter3DBinding::getConfig(lua_State* L) {
    ParticleOptions3D::pushConfig(L, lua::Userdata::check<ParticleEmitter3D>(L, 1).getConfig());
    return 1;
}

int ParticleEmitter3DBinding::setAttractor(lua_State* L) {
    ParticleEmitter3D& emitter = lua::Userdata::check<ParticleEmitter3D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= emitter.getConfig().attractors.size(), 2, "the emitter has no attractor at this index");
    emitter.setAttractor(static_cast<std::size_t>(index - 1), lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int ParticleEmitter3DBinding::particle(lua_State* L) {
    const ParticleEmitter3D& emitter = lua::Userdata::check<ParticleEmitter3D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= emitter.getCount(), 2, "the emitter has no live particle at this index");
    const ParticleEmitter3D::Particle found = emitter.getParticle(static_cast<std::size_t>(index - 1));
    lua_createtable(L, 0, 8);
    lua::Stack::push(L, found.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, found.velocity);
    lua_setfield(L, -2, "velocity");
    lua::Stack::push(L, found.age);
    lua_setfield(L, -2, "age");
    lua::Stack::push(L, found.lifetime);
    lua_setfield(L, -2, "lifetime");
    lua::Stack::push(L, found.size.x);
    lua_setfield(L, -2, "width");
    lua::Stack::push(L, found.size.y);
    lua_setfield(L, -2, "height");
    lua::Stack::push(L, found.rotation);
    lua_setfield(L, -2, "rotation");
    lua::Stack::push(L, found.color);
    lua_setfield(L, -2, "color");
    return 1;
}

int ParticleEmitter3DBinding::positions(lua_State* L) {
    const std::span<const haylen::math::Vec3> places = lua::Userdata::check<ParticleEmitter3D>(L, 1).getPositions();
    lua::Stack::push(L, std::vector<haylen::math::Vec3>(places.begin(), places.end()));
    return 1;
}

int ParticleEmitter3DBinding::readPositions(lua_State* L) {
    const std::span<const haylen::math::Vec3> places = lua::Userdata::check<ParticleEmitter3D>(L, 1).getPositions();
    const std::span<float> target = lua::core::FloatBufferBinding::readRange(L, 2);
    const std::size_t count = std::min(places.size(), target.size() / 3);
    for (std::size_t index = 0; index < count; ++index) {
        target[index * 3] = places[index].x;
        target[index * 3 + 1] = places[index].y;
        target[index * 3 + 2] = places[index].z;
    }

    lua::Stack::push(L, count);
    return 1;
}

void ParticleEmitter3DBinding::pushObservations(lua_State* L, std::span<const ParticleEmitter3D::Observation> observations) {
    lua_createtable(L, static_cast<int>(observations.size()), 0);
    for (std::size_t index = 0; index < observations.size(); ++index) {
        const ParticleEmitter3D::Observation& observation = observations[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, observation.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, observation.position);
        lua_setfield(L, -2, "position");
        lua::Stack::push(L, observation.velocity);
        lua_setfield(L, -2, "velocity");
        lua::Stack::push(L, observation.age);
        lua_setfield(L, -2, "age");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int ParticleEmitter3DBinding::on(lua_State* L) {
    ParticleEmitter3D& emitter = lua::Userdata::check<ParticleEmitter3D>(L, 1);
    static_cast<void>(lua::Stack::read<Event>(L, 2));
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, function = listener.function](std::span<const ParticleEmitter3D::Observation> observations) {
        lua::Runtime::runReporting(main, [main, &function, &observations] {
            lua::Runtime::protectedRun(main, [&function, &observations](lua_State* state) {
                if (function->push(state)) {
                    pushObservations(state, observations);
                    lua_call(state, 1, 0);
                }
            });
        });
    };
    // clang-format on
    lua::Owners::pushConnection(L, listener, emitter.observed.connect(std::move(slot), {.owner = listener.lifetime}));
    return 1;
}

void ParticleEmitter3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ParticleEmitter3D> builder(L);
    ParticleMethods3D<ParticleEmitter3D>::addPlace(builder);
    ParticleMethods3D<ParticleEmitter3D>::addEmission(builder);
    // clang-format off
    builder.function("burst", &lua::Binding::native<&burst>)
        .function("configure", &lua::Binding::native<&configure>)
        .function("setAttractor", &lua::Binding::native<&setAttractor>)
        .function("particle", &lua::Binding::native<&particle>)
        .function("positions", &lua::Binding::native<&positions>)
        .function("readPositions", &lua::Binding::native<&readPositions>)
        .function("on", &lua::Binding::native<&on>)
        .property("simulation", &lua::Binding::method<&ParticleEmitter3D::getSimulation>)
        .property("cycleTime", &lua::Binding::method<&ParticleEmitter3D::getCycleTime>)
        .property("config", &lua::Binding::native<&getConfig>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ParticleEmitter3D>>)
        .install();
    // clang-format on
    lua::RenderParts3D::add<ParticleEmitter3D>(L);
}

} // namespace haylen::lua::particles3d
