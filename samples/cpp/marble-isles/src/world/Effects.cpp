#include "world/Effects.hpp"

#include <format>

#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"

namespace marble {

using haylen::particles3d::ParticleEffect3D;
using haylen::particles3d::Particles3DPlugin;

Effects::Effects(Stage& stage) {
    haylen::core::Engine& engine = stage.getEngine();
    for (std::size_t index = 0; index < kEffects.size(); ++index) {
        const auto effect = engine.getAssets().load<std::shared_ptr<ParticleEffect3D>>("particles3d", std::format("effects/{}.particles3d", kEffects[index].file));
        systems[index] = engine.getService<Particles3DPlugin>().makeSystem(*effect);
        stage.getView()->addPart(systems[index]);
    }
}

void Effects::play(Kind kind, haylen::math::Vec3 position) {
    const auto index = static_cast<std::size_t>(kind);
    systems[index]->setPosition(position);
    systems[index]->getEmitter(0)->burst(kEffects[index].count);
}

void Effects::update(float seconds) {
    for (const auto& system : systems) {
        system->update(seconds);
    }
}

} // namespace marble
