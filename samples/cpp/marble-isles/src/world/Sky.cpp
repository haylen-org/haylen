#include "world/Sky.hpp"

#include <array>

#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"

namespace marble {

using haylen::lighting3d::Environment3D;
using haylen::lighting3d::Light3D;
using haylen::math::Vec3;

void Sky::light(Stage& stage, const CourseLook& look) {
    Environment3D::Options options;
    options.sky = Environment3D::Sky::Shader;
    options.shader = stage.loadShader("isles-sky");
    options.ambient = Environment3D::Ambient::Hemisphere;
    options.ambientColor = look.ambient.sky;
    options.groundColor = look.ambient.ground;
    options.ambientIntensity = look.ambient.intensity;
    options.lightInterval = 0.0F;

    // A sky shader takes light, so the colors of the file turn from sRGB into linear light.
    Environment3D sky = Environment3D::create(options);
    const Vec3 toward = look.sun.direction * -1.0F;
    sky.set("sky_zenith", look.sky.zenith.getLinear());
    sky.set("sky_horizon", look.sky.horizon.getLinear());
    sky.set("sky_clouds", look.sky.clouds.getLinear());
    sky.set("sky_shade", look.sky.shade.getLinear());
    sky.set("sky_sun", look.sky.sun.getLinear());
    sky.set("sky_direction", std::array{toward.x, toward.y, toward.z, look.sky.stars});
    stage.getView()->setEnvironment(sky);

    Light3D sun;
    sun.type = Light3D::Type::Directional;
    sun.color = look.sun.color;
    sun.intensity = look.sun.intensity;
    sun.direction = look.sun.direction;
    sun.castsShadows = true;
    sun.shadowDistance = 34.0F;
    sun.shadowCascades = 3;
    sun.shadowCascadeSplit = 0.4F;
    stage.getView()->addLight(sun);
}

} // namespace marble
