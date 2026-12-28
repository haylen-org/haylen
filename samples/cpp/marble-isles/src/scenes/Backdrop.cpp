#include "scenes/Backdrop.hpp"

#include <cmath>

#include "course/CourseData.hpp"
#include "course/CourseList.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/math/Math.hpp"
#include "play/Lens.hpp"

namespace marble {

using haylen::math::Vec3;

Backdrop::Backdrop(haylen::core::Engine& owner, std::size_t course) : engine(owner), world(std::make_unique<CourseWorld>(owner, CourseData::load(owner.getPackage(), CourseList::kNames.at(course)))), camera(Lens::makeCamera(owner)) {}

void Backdrop::update(float seconds) {
    time += seconds;
    world->update(seconds, 1.0F);

    // The eye circles around a point that wanders along the way and back.
    const float share = 0.5F - 0.5F * std::cos(time * haylen::math::Math::kTau / kFlight);
    const Vec3 target = world->getWay().getPointAt(0.12F + 0.76F * share);
    const float angle = 0.75F + time * 0.05F;
    camera.position = target + Vec3{std::sin(angle) * 17.0F, 8.5F, std::cos(angle) * 17.0F};
    camera.lookAt(target + Vec3{0.0F, 0.5F, 0.0F});
    Lens::fit(camera, Lens::getAspect(engine));
}

void Backdrop::render() const {
    engine.getService<haylen::graphics3d::Renderer3D>().render(world->getStage().getView(), camera);
}

} // namespace marble
