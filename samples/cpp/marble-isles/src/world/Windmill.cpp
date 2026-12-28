#include "world/Windmill.hpp"

#include <cmath>

#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace marble {

using haylen::math::Mat4;
using haylen::math::Quat;

Windmill::Windmill(Stage& stage, const Mat4& where) : figure(stage.getView(), stage.loadModel("models/moving/windmill"), where) {}

void Windmill::step(float) {}

void Windmill::update(float seconds, float) {
    turn = std::fmod(turn + kSpeed * seconds, haylen::math::Math::kTau);
    figure.setPart("wheel", Mat4::compose({}, Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, turn), {1.0F, 1.0F, 1.0F}));
}

} // namespace marble
