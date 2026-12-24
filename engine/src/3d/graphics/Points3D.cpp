#include "haylen/3d/graphics/Points3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/graphics/PointMesher3D.hpp"
#include "3d/graphics/StrokeBody3D.hpp"
#include "3d/graphics/StrokeKit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

struct Points3D::State {
    // Makes the mesh and the material of what changed, and returns whether there is something to draw.
    [[nodiscard]] bool refresh();
    void build(float reach);

    // How far a point draws past its middle in meters of the mesh, as far as the corner of a square one.
    [[nodiscard]] float getReach() const noexcept;
    [[nodiscard]] StrokeKit3D::PointLook getLook() const noexcept;
    [[nodiscard]] StrokeBody3D::Piece getPiece(std::size_t index) const noexcept;
    [[nodiscard]] std::size_t getCount() const noexcept {
        return options.data ? options.data->points.size() : 0;
    }

    std::shared_ptr<StrokeKit3D> kit;
    Options options;

    // The data that `setData` wrote, which the options show too, or null for data that others may share.
    std::shared_ptr<PointData3D> own;
    std::shared_ptr<const Material3D> material;
    StrokeBody3D body;
    float builtReach = 0.0F;
    bool dataChanged = true;
    bool lookChanged = true;
    bool changed = true;
};

float Points3D::State::getReach() const noexcept {
    const float largest = options.data->sizes.empty() ? options.size : *std::ranges::max_element(options.data->sizes);
    return StrokeBody3D::roundReach(options.draw, largest * 0.5F * std::numbers::sqrt2_v<float>);
}

// A texture may hold holes, which an image of the depth would fill.
StrokeKit3D::PointLook Points3D::State::getLook() const noexcept {
    return {
        .draw = options.draw,
        .shape = options.shape,
        .size = options.data->sizes.empty() ? options.size : 1.0F,
        .rotation = options.rotation,
        .translucent = options.texture.isValid() || options.color.a < 1.0F ||
                       std::ranges::any_of(
                           options.data->colors, [](const math::Color& color) { return color.a < 1.0F; }),
    };
}

StrokeBody3D::Piece Points3D::State::getPiece(std::size_t index) const noexcept {
    const PointData3D& data = *options.data;
    const float size = data.sizes.empty() ? options.size : data.sizes[index];
    return {.from = data.points[index], .to = data.points[index], .fromWidth = size, .toWidth = size, .place = static_cast<std::uint32_t>(index)};
}

bool Points3D::State::refresh() {
    if (getCount() == 0) {
        return false;
    }

    // A move of the whole changes neither the mesh nor the material.
    if (!dataChanged && !lookChanged) {
        return true;
    }

    if (const float reach = getReach(); dataChanged || reach != builtReach) {
        build(reach);
        builtReach = reach;
        dataChanged = false;
    }

    material = kit->getPointMaterial(getLook(), options.texture);
    lookChanged = false;
    return true;
}

void Points3D::State::build(float reach) {
    const PointData3D& data = *options.data;

    // clang-format off
    const auto writeVertices = [&data](std::size_t capacity, MeshData3D& mesh) {
        PointMesher3D::writeVertices(data, capacity, mesh);
    };
    // clang-format on
    const StrokeBody3D::Shape shape{.data = options.data, .changing = own != nullptr, .box = math::Box3D::bounds(data.points), .reach = reach, .pieces = data.points.size(), .indices = PointMesher3D::kPointIndices};
    body.build(*kit, shape, {.vertices = writeVertices, .indices = PointMesher3D::writeIndices});
}

Points3D::Points3D(std::shared_ptr<StrokeKit3D> sharedKit, Options value) : state(std::make_unique<State>()) {
    state->kit = std::move(sharedKit);
    setOptions(std::move(value));
}

Points3D::~Points3D() = default;

const Points3D::Options& Points3D::getOptions() const noexcept {
    return state->options;
}

void Points3D::check(const Options& value) {
    if (!(std::isfinite(value.size) && value.size >= 0.0F)) {
        throw std::invalid_argument("The size of the points of 3D must be a finite number of 0 or more.");
    }

    if (!std::isfinite(value.rotation)) {
        throw std::invalid_argument("The rotation of the points of 3D must be a finite number.");
    }

    if (value.texture.isValid() && value.texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument("The points of 3D take a flat texture.");
    }

    value.draw.check();
    math::ColorCheck::check(value.color, "color", "the points of 3D");
    RenderWorld3D::checkTransform(value.transform);
}

void Points3D::setOptions(Options value) {
    check(value);
    const bool other = value.data != state->options.data;
    if (other && value.data) {
        value.data->validate();
    }

    if (other) {
        state->own.reset();
        state->dataChanged = true;
    }

    state->options = std::move(value);
    state->lookChanged = true;
    state->changed = true;
}

void Points3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
    state->changed = true;
}

void Points3D::setColor(math::Color value) {
    math::ColorCheck::check(value, "color", "the points of 3D");
    state->lookChanged = state->lookChanged || (value.a < 1.0F) != (state->options.color.a < 1.0F);
    state->options.color = value;
    state->changed = true;
}

// The options and the points hold the data that the points wrote, so a third holder keeps what it got and the points write into new data. Data that a holder which left had shared still has its mesh in the kit, which the write outdates.
void Points3D::setData(const PointData3D& value) {
    constexpr long kHolders = 2;
    value.validate();
    if (state->own && state->own.use_count() == kHolders) {
        state->kit->forgetMeshes(state->own);
        *state->own = value;
    } else {
        state->own = std::make_shared<PointData3D>(value);
        state->options.data = state->own;
    }

    state->dataChanged = true;
    state->lookChanged = true;
    state->changed = true;
}

void Points3D::prepare(RenderWorld3D& world) {
    State& current = *state;
    if (!current.changed || !current.kit->isRunning()) {
        return;
    }

    current.changed = false;
    if (!current.refresh()) {
        current.body.leave(world);
        return;
    }

    RenderWorld3D::InstanceOptions shown;
    shown.transform = current.options.transform;
    shown.tint = current.options.color;
    current.body.show(world, current.options.draw, std::span(current.material.get(), 1), std::move(shown));
}

bool Points3D::owns(MeshInstance3D instance) const noexcept {
    return state->body.holds(instance);
}

std::optional<RenderWorld3D::Hit> Points3D::raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    const State& current = *state;
    return current.body.raycast(world, current.options.draw, current.getCount(), [&current](std::size_t index) { return current.getPiece(index); }, ray, options);
}

std::optional<MeshInstance3D> Points3D::findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    const State& current = *state;
    return current.body.findInside(world, current.options.draw, current.getCount(), [&current](std::size_t index) { return current.getPiece(index); }, frustum, options);
}

void Points3D::shiftOrigin(const math::DVec3& offset) {
    setTransform(offset.rebase(state->options.transform));
}

void Points3D::leave(RenderWorld3D& world) noexcept {
    state->body.leave(world);
    state->changed = true;
}

} // namespace haylen::graphics3d
