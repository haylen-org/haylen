#include "world/Fan.hpp"

#include <cmath>

#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"

namespace marble {

using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;
using haylen::particles3d::ParticleEffect3D;
using haylen::particles3d::Particles3DPlugin;
using haylen::physics3d::ForceField3D;

Fan::Fan(Stage& stage, const CourseData::Fan& fan) : figure(stage.getView(), stage.loadModel("models/moving/fan"), fan.place.getTransform()) {
    const Quat rotation = Quat::fromAxisAngle(Vec3::up(), fan.place.yaw);
    const Vec3 forward = fan.place.getForward();
    const Vec3 hub = fan.place.position + Vec3{0.0F, 0.95F, 0.0F};

    ForceField3D::Options options;
    options.kind = ForceField3D::Kind::Directional;
    options.position = hub + forward * (fan.reach / 2.0F);
    options.rotation = rotation;
    options.size = {2.3F, 2.6F, fan.reach};
    options.direction = forward;
    options.strength = fan.force;
    wind = std::make_unique<ForceField3D>(stage.getPhysics(), options);

    haylen::core::Engine& engine = stage.getEngine();
    const auto effect = engine.getAssets().load<std::shared_ptr<ParticleEffect3D>>("particles3d", "effects/wind.particles3d");
    streaks = engine.getService<Particles3DPlugin>().makeSystem(*effect);
    streaks->setPosition(hub);
    streaks->setRotation(rotation);
    stage.getView()->addPart(streaks);
}

void Fan::step(float seconds) {
    time = std::fmod(time + seconds, kGust + kCalm);
    if (wind->getOptions().enabled != isBlowing()) {
        ForceField3D::Options options = wind->getOptions();
        options.enabled = isBlowing();
        wind->setOptions(options);
    }
}

void Fan::update(float seconds, float) {
    const float wanted = isBlowing() ? 15.0F : 1.5F;
    speed += (wanted - speed) * (1.0F - std::exp(-5.0F * seconds));
    turn = std::fmod(turn + speed * seconds, haylen::math::Math::kTau);
    figure.setPart("wheel", Mat4::compose({}, Quat::fromAxisAngle(Vec3{0.0F, 0.0F, 1.0F}, turn), {1.0F, 1.0F, 1.0F}));

    streaks->setEmitting(isBlowing());
    streaks->update(seconds);
}

} // namespace marble
