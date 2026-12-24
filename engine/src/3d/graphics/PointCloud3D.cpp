#include "haylen/3d/graphics/PointCloud3D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/graphics/PointCloudBody3D.hpp"
#include "3d/graphics/PointCloudKit3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

struct PointCloud3D::State {
    std::shared_ptr<PointCloudKit3D> kit;
    Options options;
    std::shared_ptr<PointCloudBody3D> body;
    bool lookChanged = true;
};

PointCloud3D::PointCloud3D(std::shared_ptr<PointCloudKit3D> sharedKit, Options value) : state(std::make_unique<State>()) {
    state->body = std::make_shared<PointCloudBody3D>(sharedKit->makeId());
    state->kit = std::move(sharedKit);
    setOptions(std::move(value));
}

PointCloud3D::~PointCloud3D() = default;

const PointCloud3D::Options& PointCloud3D::getOptions() const noexcept {
    return state->options;
}

void PointCloud3D::check(const Options& value) {
    if (!(std::isfinite(value.pixelSpacing) && value.pixelSpacing > 0.0F)) {
        throw std::invalid_argument("The gap between the points of a point cloud must be a finite number of pixels above 0.");
    }

    if (value.size && !(std::isfinite(*value.size) && *value.size > 0.0F)) {
        throw std::invalid_argument("The size of the points of a point cloud must be a finite number above 0. Leave it out for points as wide as the gaps between them.");
    }

    value.draw.check();
    math::ColorCheck::check(value.color, "color", "a point cloud");
    RenderWorld3D::checkTransform(value.transform);
}

void PointCloud3D::setOptions(Options value) {
    check(value);
    if (value.data != state->options.data) {
        state->body->setNodes(value.data ? state->kit->getNodes(value.data) : nullptr);
    }

    state->body->setDetail(value.pixelSpacing, value.draw.castsShadows);
    state->kit->invalidate();
    const bool sameLook = value.data == state->options.data && value.size == state->options.size && value.shape == state->options.shape && value.draw == state->options.draw;
    state->lookChanged = state->lookChanged || !sameLook;
    state->options = std::move(value);
}

void PointCloud3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
}

void PointCloud3D::setColor(math::Color value) {
    math::ColorCheck::check(value, "color", "a point cloud");
    state->options.color = value;
}

void PointCloud3D::see(const RenderWorld3D::View& view) {
    const Options& options = state->options;
    if (!options.data || !options.draw.visible || (options.draw.layers & view.camera.layers) == 0 || !state->kit->isRunning()) {
        return;
    }

    // A cloud that a scale of 0 flattens shows nothing.
    if (!options.transform.isInvertible()) {
        return;
    }

    const math::Mat4 projection = view.camera.getProjectionMatrix(view.pixels, math::Mat4::DepthRange::ZeroToOne, false);
    state->kit->see(state->body, {.clip = projection * view.camera.getViewMatrix() * options.transform, .height = view.pixels.y});
}

void PointCloud3D::prepare(RenderWorld3D& world) {
    if (!state->kit->isRunning()) {
        return;
    }

    state->kit->update();
    state->body->show(world, *state->kit, state->options, std::exchange(state->lookChanged, false));
}

bool PointCloud3D::owns(MeshInstance3D instance) const noexcept {
    return state->body->holds(instance);
}

std::optional<RenderWorld3D::Hit> PointCloud3D::raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    return state->body->raycast(world, *state->kit, state->options, ray, options);
}

std::optional<MeshInstance3D> PointCloud3D::findInside(const RenderWorld3D&, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    return state->body->findInside(*state->kit, state->options, frustum, options);
}

void PointCloud3D::shiftOrigin(const math::DVec3& offset) {
    setTransform(offset.rebase(state->options.transform));
}

void PointCloud3D::leave(RenderWorld3D& world) noexcept {
    state->body->leave(world);
    state->lookChanged = true;
}

} // namespace haylen::graphics3d
