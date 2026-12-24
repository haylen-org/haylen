#include "3d/particles/Particles3DBinding.hpp"

#include <stdexcept>
#include <utility>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "3d/particles/Cloth3DBinding.hpp"
#include "3d/particles/Fluid3DBinding.hpp"
#include "3d/particles/HeightField3DBinding.hpp"
#include "3d/particles/MeshShape3DBinding.hpp"
#include "3d/particles/ParticleEffect3DBinding.hpp"
#include "3d/particles/ParticleEmitter3DBinding.hpp"
#include "3d/particles/ParticleOptions3D.hpp"
#include "3d/particles/ParticleSystem3DBinding.hpp"
#include "3d/particles/Trail3DBinding.hpp"
#include "3d/particles/VectorField3DBinding.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::EmitterConfig3D;
using haylen::particles3d::ParticleEffect3D;

haylen::particles3d::Particles3DPlugin& Particles3DBinding::getPlugin(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::particles3d::Particles3DPlugin>();
}

std::uint64_t Particles3DBinding::readSeed(lua_State* L, int index) {
    lua_Integer seed = 0;
    lua::Options::unchecked(L, index).read("seed", seed);
    return static_cast<std::uint64_t>(seed);
}

int Particles3DBinding::newEmitter(lua_State* L) {
    const ParticleEffect3D* effect = lua::Userdata::test<ParticleEffect3D>(L, 1);
    if (effect == nullptr) {
        EmitterConfig3D config = ParticleOptions3D::readConfig(L, 1, {}, kSeedFields);
        lua::Stack::push(L, getPlugin(L).makeEmitter(std::move(config), readSeed(L, 1)));
        return 1;
    }

    if (effect->isComposite()) {
        throw std::runtime_error("The particle effect holds several emitters, so create it with \"particles3d.newSystem\".");
    }

    EmitterConfig3D config = effect->config;
    std::uint64_t seed = 0;
    if (!lua_isnoneornil(L, 2)) {
        config = ParticleOptions3D::readConfig(L, 2, std::move(config), kSeedFields);
        seed = readSeed(L, 2);
    }

    lua::Stack::push(L, getPlugin(L).makeEmitter(std::move(config), seed));
    return 1;
}

int Particles3DBinding::newSystem(lua_State* L) {
    const ParticleEffect3D& effect = lua::Userdata::check<ParticleEffect3D>(L, 1);
    const bool seeded = lua::Options::find(L, 2, {kSeedFields}).has_value();
    lua::Stack::push(L, getPlugin(L).makeSystem(effect, seeded ? readSeed(L, 2) : 0));
    return 1;
}

int Particles3DBinding::newTrail(lua_State* L) {
    haylen::particles3d::Trail3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        options = ParticleOptions3D::readTrail(L, 1, std::move(options));
    }

    lua::Stack::push(L, getPlugin(L).makeTrail(std::move(options)));
    return 1;
}

int Particles3DBinding::setEffect(lua_State* L) {
    getPlugin(L).setEffect(lua::Userdata::check<haylen::nodes::Component>(L, 1), lua::Userdata::checkShared<ParticleEffect3D>(L, 2));
    return 0;
}

int Particles3DBinding::setEmitter(lua_State* L) {
    getPlugin(L).setEmitter(lua::Userdata::check<haylen::nodes::Component>(L, 1), ParticleOptions3D::readConfig(L, 2, {}));
    return 0;
}

int Particles3DBinding::getSystem(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getSystem(lua::Userdata::check<haylen::nodes::Component>(L, 1)));
    return 1;
}

int Particles3DBinding::getEmitter(lua_State* L) {
    lua::Stack::push(L, getPlugin(L).getEmitter(lua::Userdata::check<haylen::nodes::Component>(L, 1)));
    return 1;
}

int Particles3DBinding::support(lua_State* L) {
    const haylen::particles3d::Particles3DPlugin::Support answer = getPlugin(L).getSupport();
    lua::graphics3d::ViewEffect3DBinding::pushSupport(L, {.state = answer.state, .reason = answer.reason});
    lua_pushinteger(L, static_cast<lua_Integer>(answer.maxParticles));
    lua_setfield(L, -2, "maxParticles");
    return 1;
}

int Particles3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newEmitter", &lua::Binding::native<&newEmitter>},
        {"newSystem", &lua::Binding::native<&newSystem>},
        {"newTrail", &lua::Binding::native<&newTrail>},
        {"newFluid", &lua::Binding::native<&Fluid3DBinding::newFluid>},
        {"newCloth", &lua::Binding::native<&Cloth3DBinding::newCloth>},
        {"newMeshShape", &lua::Binding::native<&MeshShape3DBinding::newMeshShape>},
        {"newHeightField", &lua::Binding::native<&HeightField3DBinding::newHeightField>},
        {"newVectorField", &lua::Binding::native<&VectorField3DBinding::newVectorField>},
        {"setEffect", &lua::Binding::native<&setEffect>},
        {"setEmitter", &lua::Binding::native<&setEmitter>},
        {"system", &lua::Binding::native<&getSystem>},
        {"emitter", &lua::Binding::native<&getEmitter>},
        {"support", &lua::Binding::native<&support>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Particles3DBinding::pushEffect(lua_State* L, std::shared_ptr<ParticleEffect3D> effect) {
    lua::Userdata::emplace<ParticleEffect3D>(L, std::move(effect));
}

void Particles3DBinding::install(lua_State* L) {
    ParticleEffect3DBinding::install(L);
    MeshShape3DBinding::install(L);
    HeightField3DBinding::install(L);
    VectorField3DBinding::install(L);
    ParticleEmitter3DBinding::install(L);
    ParticleSystem3DBinding::install(L);
    Trail3DBinding::install(L);
    Fluid3DBinding::install(L);
    Cloth3DBinding::install(L);
    lua::Binding::preload(L, "haylen.particles3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::particles3d
