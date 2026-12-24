#include "haylen/3d/graphics/Lines3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/graphics/LineMesher3D.hpp"
#include "3d/graphics/StrokeBody3D.hpp"
#include "3d/graphics/StrokeKit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

struct Lines3D::State {
    // Finds the segments of new data, which rays meet before the next frame draws them.
    void readData();

    // Makes the mesh and the material of what changed, and returns whether there is something to draw.
    [[nodiscard]] bool refresh();
    void build(float reach);

    // How far the lines draw past their points in meters of the mesh, where a joint or a cap reaches farther than the side of a line.
    [[nodiscard]] float getReach() const noexcept;
    [[nodiscard]] StrokeKit3D::LineLook getLook() const noexcept;
    [[nodiscard]] StrokeBody3D::Piece getPiece(std::size_t index) const noexcept;

    std::shared_ptr<StrokeKit3D> kit;
    Options options;

    // The data that `setData` wrote, which the options show too, or null for data that others may share.
    std::shared_ptr<LineData3D> own;
    std::vector<LineMesher3D::Segment> segments;
    std::vector<std::uint32_t> places;
    math::Box3D box;
    std::shared_ptr<const Material3D> material;
    StrokeBody3D body;
    float builtReach = 0.0F;
    bool dataChanged = true;
    bool lookChanged = true;
    bool changed = true;
};

float Lines3D::State::getReach() const noexcept {
    const float widest = options.data->widths.empty() ? options.width : *std::ranges::max_element(options.data->widths);
    const float corner = options.join == Join::Miter ? std::max(options.miterLimit, std::numbers::sqrt2_v<float>) : std::numbers::sqrt2_v<float>;
    return StrokeBody3D::roundReach(options.draw, widest * 0.5F * corner);
}

StrokeKit3D::LineLook Lines3D::State::getLook() const noexcept {
    StrokeKit3D::LineLook look{
        .draw = options.draw,
        .join = options.join,
        .cap = options.cap,
        .width = options.data->widths.empty() ? options.width : 1.0F,
        .miterLimit = options.miterLimit,
        .translucent = options.color.a < 1.0F || std::ranges::any_of(
                                                     options.data->colors, [](const math::Color& color) { return color.a < 1.0F; }),
    };

    // A list of an odd count goes on with its gaps and dashes swapped, so every second length is a gap.
    const std::vector<float>& dashes = options.dashes;
    const std::size_t count = dashes.size() % 2 == 0 ? dashes.size() : dashes.size() * 2;
    for (std::size_t length = 0; length < count; length += 2) {
        look.dashStarts[length / 2] = look.dashPeriod;
        look.dashEnds[length / 2] = look.dashPeriod + dashes[length % dashes.size()];
        look.dashPeriod = look.dashEnds[length / 2] + dashes[(length + 1) % dashes.size()];
    }

    return look;
}

StrokeBody3D::Piece Lines3D::State::getPiece(std::size_t index) const noexcept {
    const LineData3D& data = *options.data;
    const LineMesher3D::Segment& segment = segments[index];
    return {
        .from = data.points[segment.from],
        .to = data.points[segment.to],
        .fromWidth = data.widths.empty() ? options.width : data.widths[segment.from],
        .toWidth = data.widths.empty() ? options.width : data.widths[segment.to],
        .place = segment.from,
    };
}

void Lines3D::State::readData() {
    segments.clear();
    box = {};
    if (options.data && !options.data->points.empty()) {
        LineMesher3D::findSegments(*options.data, segments, places);
        box = math::Box3D::bounds(options.data->points);
    }

    dataChanged = true;
    lookChanged = true;
    changed = true;
}

bool Lines3D::State::refresh() {
    if (segments.empty()) {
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

    material = kit->getLineMaterial(getLook());
    lookChanged = false;
    return true;
}

void Lines3D::State::build(float reach) {
    const LineData3D& data = *options.data;

    // clang-format off
    const auto writeVertices = [this, &data](std::size_t capacity, MeshData3D& mesh) {
        LineMesher3D::writeVertices(data, segments, capacity, mesh);
    };
    // clang-format on
    const StrokeBody3D::Shape shape{.data = options.data, .changing = own != nullptr, .box = box, .reach = reach, .pieces = segments.size(), .indices = LineMesher3D::kSegmentIndices};
    body.build(*kit, shape, {.vertices = writeVertices, .indices = LineMesher3D::writeIndices});
}

Lines3D::Lines3D(std::shared_ptr<StrokeKit3D> sharedKit, Options value) : state(std::make_unique<State>()) {
    state->kit = std::move(sharedKit);
    setOptions(std::move(value));
}

Lines3D::~Lines3D() = default;

const Lines3D::Options& Lines3D::getOptions() const noexcept {
    return state->options;
}

void Lines3D::check(const Options& value) {
    if (!(std::isfinite(value.width) && value.width >= 0.0F)) {
        throw std::invalid_argument("The width of the lines of 3D must be a finite number of 0 or more.");
    }

    if (!(std::isfinite(value.miterLimit) && value.miterLimit >= 1.0F)) {
        throw std::invalid_argument("The miter limit of the lines of 3D must be a finite number of 1 or more.");
    }

    const std::vector<float>& dashes = value.dashes;
    const std::size_t most = dashes.size() % 2 == 0 ? kMaxDashes : kMaxDashes / 2;
    if (dashes.size() > most) {
        throw std::invalid_argument(std::format("The dashes of the lines of 3D are at most {} lengths, or {} for an odd count, which repeats twice.", kMaxDashes, kMaxDashes / 2 - 1));
    }

    const bool lengths = std::ranges::all_of(dashes, [](float length) { return std::isfinite(length) && length >= 0.0F; });
    if (!lengths || (!dashes.empty() && !std::ranges::any_of(dashes, [](float length) { return length > 0.0F; })) || !std::isfinite(value.dashOffset)) {
        throw std::invalid_argument("The dashes of the lines of 3D must be finite numbers of 0 or more, at least one of them above 0, and their offset a finite number.");
    }

    value.draw.check();
    math::ColorCheck::check(value.color, "color", "the lines of 3D");
    RenderWorld3D::checkTransform(value.transform);
}

void Lines3D::setOptions(Options value) {
    check(value);
    const bool other = value.data != state->options.data;
    if (other && value.data) {
        value.data->validate();
    }

    state->options = std::move(value);
    state->lookChanged = true;
    state->changed = true;
    if (other) {
        state->own.reset();
        state->readData();
    }
}

void Lines3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
    state->changed = true;
}

void Lines3D::setColor(math::Color value) {
    math::ColorCheck::check(value, "color", "the lines of 3D");
    state->lookChanged = state->lookChanged || (value.a < 1.0F) != (state->options.color.a < 1.0F);
    state->options.color = value;
    state->changed = true;
}

void Lines3D::setDashOffset(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The dash offset of the lines of 3D must be a finite number.");
    }

    state->options.dashOffset = value;
    state->changed = true;
}

// The options and the lines hold the data that the lines wrote, so a third holder keeps what it got and the lines write into new data. Data that a holder which left had shared still has its mesh in the kit, which the write outdates.
void Lines3D::setData(const LineData3D& value) {
    constexpr long kHolders = 2;
    value.validate();
    if (state->own && state->own.use_count() == kHolders) {
        state->kit->forgetMeshes(state->own);
        *state->own = value;
    } else {
        state->own = std::make_shared<LineData3D>(value);
        state->options.data = state->own;
    }

    state->readData();
}

void Lines3D::prepare(RenderWorld3D& world) {
    State& current = *state;
    if (!current.changed || !current.kit->isRunning()) {
        return;
    }

    current.changed = false;
    if (!current.refresh()) {
        current.body.leave(world);
        return;
    }

    const Options& options = current.options;

    // Dashes in points of the screen take their size from the middle of the lines.
    RenderWorld3D::InstanceOptions shown;
    shown.transform = options.transform;
    shown.tint = options.color;
    shown.customData = math::Vec4::fromVec3(current.box.getCenter(), options.dashOffset);
    current.body.show(world, options.draw, std::span(current.material.get(), 1), std::move(shown));
}

bool Lines3D::owns(MeshInstance3D instance) const noexcept {
    return state->body.holds(instance);
}

std::optional<RenderWorld3D::Hit> Lines3D::raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    const State& current = *state;
    return current.body.raycast(world, current.options.draw, current.segments.size(), [&current](std::size_t index) { return current.getPiece(index); }, ray, options);
}

std::optional<MeshInstance3D> Lines3D::findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    const State& current = *state;
    return current.body.findInside(world, current.options.draw, current.segments.size(), [&current](std::size_t index) { return current.getPiece(index); }, frustum, options);
}

void Lines3D::shiftOrigin(const math::DVec3& offset) {
    setTransform(offset.rebase(state->options.transform));
}

void Lines3D::leave(RenderWorld3D& world) noexcept {
    state->body.leave(world);
    state->changed = true;
}

} // namespace haylen::graphics3d
