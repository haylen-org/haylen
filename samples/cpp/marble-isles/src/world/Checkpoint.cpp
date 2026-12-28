#include "world/Checkpoint.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"

namespace marble {

using haylen::math::Color;
using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;

Checkpoint::Checkpoint(Stage& stage, const CourseData::Place& where) : place(where), figure(stage.getView(), stage.loadModel("models/moving/checkpoint"), where.getTransform()) {
    figure.setTint("flag", Color::fromHex(0xF0473EFFU));
    update(0.0F);
}

bool Checkpoint::pass(Vec3 marble) {
    const Vec3 offset = marble - place.position;
    if (passed || std::abs(offset.y) > 2.0F || offset.getLength() > 1.9F) {
        return false;
    }

    passed = true;
    return true;
}

void Checkpoint::update(float seconds) {
    time += seconds;
    rise += ((passed ? 1.0F : 0.0F) - rise) * (1.0F - std::exp(-4.5F * seconds));

    // The cloth unfolds as it climbs the post.
    const float size = std::max(rise, 0.01F);
    const float sway = std::sin(time * 3.1F) * 0.16F;
    figure.setPart("flag", Mat4::compose({0.0F, rise * kRise, 0.0F}, Quat::fromAxisAngle(Vec3::up(), sway), {size, size, size}));
}

} // namespace marble
