#include "world/Clouds.hpp"

#include <cmath>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"

namespace marble {

using haylen::graphics3d::Material3D;
using haylen::math::Color;
using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;

Clouds::Clouds(Stage& owner, const CourseData& data) : stage(owner), berth(data.way[data.way.size() / 2] + Vec3{-26.0F, 9.0F, 14.0F}), balloon(owner.getView(), owner.loadModel("models/moving/balloon"), Mat4::identity()) {
    scatter(data.way[data.way.size() / 2]);
    transforms.resize(clouds.size());
    place();

    const Material3D material = Material3D::create({.baseColor = Color::lerp(data.look.sky.clouds, data.look.sky.shade, 0.15F), .roughness = 1.0F});
    copies = stage.addCopies(stage.loadModel("models/still/cloud"), transforms, material);
    stage.getView()->setCastsShadows(copies, false);
    stage.getView()->setReceivesShadows(copies, false);
}

// Most clouds lie thick under the course and a few float around it, spread by a seed of their own, so a course always looks the same.
void Clouds::scatter(Vec3 middle) {
    haylen::math::Random random(17);
    for (int index = 0; index < kCount; ++index) {
        const bool isLow = index % 9 != 0;
        const float angle = random.range(0.0F, haylen::math::Math::kTau);
        const float reach = isLow ? 150.0F * std::sqrt(random.range(0.0F, 1.0F)) : random.range(60.0F, 130.0F);
        const float height = isLow ? random.range(-34.0F, -27.0F) : random.range(6.0F, 22.0F);

        Cloud cloud;
        cloud.position = middle + Vec3{std::cos(angle) * reach, height, std::sin(angle) * reach};
        cloud.scale = isLow ? random.range(5.0F, 10.0F) : random.range(2.0F, 4.5F);
        cloud.yaw = random.range(-0.4F, 0.4F);
        cloud.speed = random.range(0.15F, 0.5F);
        clouds.push_back(cloud);
    }
}

void Clouds::update(float seconds) {
    time += seconds;
    place();
    stage.getView()->setBatch(copies, transforms);

    const Vec3 drift{std::sin(time * 0.07F) * 9.0F, std::sin(time * 0.31F) * 0.9F, std::cos(time * 0.05F) * 6.0F};
    balloon.setTransform(Mat4::compose(berth + drift, Quat::fromAxisAngle(Vec3::up(), time * 0.05F), {1.4F, 1.4F, 1.4F}));
}

void Clouds::place() {
    for (std::size_t index = 0; index < clouds.size(); ++index) {
        const Cloud& cloud = clouds[index];
        const Vec3 drift{std::sin(time * 0.02F * cloud.speed + cloud.yaw * 9.0F) * 14.0F, 0.0F, 0.0F};
        transforms[index] = Mat4::compose(cloud.position + drift, Quat::fromAxisAngle(Vec3::up(), cloud.yaw), {cloud.scale, cloud.scale * 0.8F, cloud.scale});
    }
}

} // namespace marble
