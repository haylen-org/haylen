#include "haylen/3d/graphics/Water3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/graphics/WaterDetail3D.hpp"
#include "3d/graphics/WaterFlow3D.hpp"
#include "3d/graphics/WaterKit3D.hpp"
#include "3d/graphics/WaterUniforms3D.hpp"
#include "3d/graphics/WaterWake3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

struct Water3D::State {
    // Moves the short waves to the time, and returns whether the water draws them.
    [[nodiscard]] bool moveDetail(double time);
    void writeDetail(bool drawn);

    // Lets go of the short waves with their images, which the material holds too.
    void dropDetail();

    // Runs the wake on by the seconds of the frame, and writes where its square lies.
    void moveWake(double seconds);
    void writeWake();

    std::shared_ptr<WaterKit3D> kit;
    Options options;
    std::unique_ptr<WaterDetail3D> detail;
    std::unique_ptr<WaterWake3D> wake;
    WaterFlow3D flow;

    // The frame that the water moved in last, the time that it showed then, and the times that its uniforms hold.
    std::optional<std::uint64_t> frame;
    std::optional<double> shown;
    std::optional<std::pair<double, double>> written;

    // Where the camera of the first view of the frame stood, the frame of that view, and whether a frame showed the water before anything pushed it.
    math::Vec3 viewer{};
    std::optional<std::uint64_t> seen;
    bool settled = false;
    bool wakeWritten = false;
    bool detailWritten = false;
    bool flowChanged = true;
    bool changed = true;
};

Water3D::Water3D(std::shared_ptr<WaterKit3D> sharedKit, Options value) : state(std::make_unique<State>()) {
    if (!value.material) {
        throw std::invalid_argument("The water of a world needs its \"material\", whose surfaces it moves.");
    }

    if (value.spectrum && !value.waves.isEmpty()) {
        throw std::invalid_argument("The water of a world takes \"waves\" or a \"spectrum\", which brings waves of its own, not both.");
    }

    const int size = value.detailSize;
    if (size != 0 && size != 64 && size != 128 && size != kMaxDetailSize) {
        throw std::invalid_argument(std::format("The \"detailSize\" of the water is 64, 128 or 256 texels, or 0 for water without short waves, not {}.", size));
    }

    if (!std::isfinite(value.foamLife) || value.foamLife <= 0.0F) {
        throw std::invalid_argument("The \"foamLife\" of the water must be a finite number of seconds above 0.");
    }

    const int side = value.wakeSize;
    if (side != 0 && side != 128 && side != 256 && side != kMaxWakeSize) {
        throw std::invalid_argument(std::format("The \"wakeSize\" of the water is 128, 256 or 512 texels, or 0 for water without wakes, not {}.", side));
    }

    if (!std::isfinite(value.wakeArea) || value.wakeArea <= 0.0F || !std::isfinite(value.wakeLife) || value.wakeLife <= 0.0F) {
        throw std::invalid_argument("The \"wakeArea\" of the water must be a finite number of meters above 0, and the \"wakeLife\" of seconds above 0.");
    }

    WaterUniforms3D::checkShader(*value.material);
    state->kit = std::move(sharedKit);
    state->options.material = std::move(value.material);
    state->options.detailSize = size;
    state->options.foamLife = value.foamLife;
    state->options.wakeSize = side;
    state->options.wakeArea = value.wakeArea;
    state->options.wakeLife = value.wakeLife;
    setWaves(std::move(value.waves));
    if (value.spectrum) {
        setSpectrum(std::move(value.spectrum));
    }

    setTime(value.time);
    setOrigin(value.origin);
    setPushers(std::move(value.pushers));
    setExclusions(std::move(value.exclusions));
    setFlow(std::move(value.flow));
    setWakeCenter(value.wakeCenter);
}

Water3D::~Water3D() = default;

const Water3D::Options& Water3D::getOptions() const noexcept {
    return state->options;
}

void Water3D::setWaves(math::GerstnerWaves3D value) {
    WaterUniforms3D::checkWaves(value);
    state->options.waves = std::move(value);
    state->options.spectrum.reset();
    state->dropDetail();
    state->changed = true;
}

void Water3D::setSpectrum(std::optional<math::WaveSpectrum3D> value) {
    state->options.waves = value ? value->getWaves() : math::GerstnerWaves3D{};
    state->options.spectrum = std::move(value);
    state->changed = true;
    if (!state->options.spectrum) {
        state->dropDetail();
    } else if (state->detail) {
        state->detail->setSpectrum(*state->options.spectrum);
    }
}

void Water3D::setTime(std::optional<double> value) {
    if (value && !std::isfinite(*value)) {
        throw std::invalid_argument("The time of the waves must be a finite number of seconds.");
    }

    state->options.time = value;
}

void Water3D::setOrigin(const math::DVec3& value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The origin of the waves must be a finite place.");
    }

    state->options.origin = value;
    state->changed = true;
}

void Water3D::setPushers(std::vector<Pusher> value) {
    WaterUniforms3D::checkPushers(value);
    state->options.pushers = std::move(value);
    state->changed = true;
}

void Water3D::setExclusions(std::vector<math::Obb3D> value) {
    WaterUniforms3D::checkExclusions(value);
    state->options.exclusions = std::move(value);
    state->changed = true;
}

void Water3D::setFlow(Flow value) {
    WaterFlow3D::check(value);
    state->options.flow = std::move(value);
    state->flowChanged = true;
}

void Water3D::setWakeCenter(std::optional<math::Vec3> value) {
    if (value && !value->isFinite()) {
        throw std::invalid_argument("The \"wakeCenter\" of the water must be a finite place.");
    }

    state->options.wakeCenter = value;
}

float Water3D::getDetailHeight() const noexcept {
    const Options& options = state->options;
    const bool draws = options.spectrum && options.detailSize > 0 && !state->kit->getRefusal(Feature::Detail);
    return draws ? options.spectrum->getDetailHeight() : 0.0F;
}

ViewEffect3D::Support Water3D::getSupport(Feature feature) const {
    if (const std::optional<std::string>& refusal = state->kit->getRefusal(feature)) {
        return {.state = ViewEffect3D::Support::State::Fallback, .reason = *refusal};
    }

    return {};
}

bool Water3D::State::moveDetail(double time) {
    if (!options.spectrum || options.detailSize == 0) {
        return false;
    }

    if (kit->getRefusal(Feature::Detail)) {
        kit->noteRefusal(Feature::Detail);
        return false;
    }

    if (!kit->isReady()) {
        return detail && detail->isStarted();
    }

    if (!detail) {
        detail = std::make_unique<WaterDetail3D>(*kit, options.detailSize);
        detail->setSpectrum(*options.spectrum);
        changed = true;
    }

    detail->advance(time, options.foamLife);
    return true;
}

void Water3D::State::dropDetail() {
    if (!detail) {
        return;
    }

    detail.reset();
    for (const std::string_view name : {"water_displacement", "water_slopes"}) {
        options.material->setTexture(name, {});
    }
}

void Water3D::State::writeDetail(bool drawn) {
    Material3D& material = *options.material;
    if (drawn) {
        material.setTexture("water_displacement", detail->getDisplacement());
        material.set("water_layers", std::array{static_cast<float>(detail->getLayer()), static_cast<float>(detail->getLayerBefore()), 0.0F, 0.0F});
        material.setTexture("water_slopes", detail->getSlopes());
    }

    if (changed || drawn != detailWritten) {
        WaterUniforms3D::writeDetail(material, drawn ? detail->getLengths() : std::array<float, WaterDetail3D::kCascades>{1.0F, 1.0F, 1.0F}, drawn ? options.detailSize : 0, options.origin);
        detailWritten = drawn;
    }
}

// The wake starts with the first thing that pushes the water, so water that nothing touches keeps no square for it.
void Water3D::State::moveWake(double seconds) {
    if (options.wakeSize == 0 || (!wake && options.pushers.empty())) {
        settled = settled || options.pushers.empty();
        return;
    }

    if (kit->getRefusal(Feature::Wake)) {
        kit->noteRefusal(Feature::Wake);
        return;
    }

    if (!kit->isWakeReady()) {
        return;
    }

    if (!wake) {
        wake = std::make_unique<WaterWake3D>(*kit, options.wakeSize, options.wakeArea, options.wakeLife, settled);
    }

    const math::Vec3 center = options.wakeCenter.value_or(viewer);
    wake->advance(seconds, options.origin + math::DVec3::fromVec3(center), options.origin, options.pushers, flow);
}

void Water3D::State::writeWake() {
    const bool visible = wake && wake->isShown();
    if (visible) {
        options.material->setTexture("water_wake_heights", wake->getMap());
        options.material->setTexture("water_wake_map", wake->getMap());
    }

    if (visible || wakeWritten) {
        options.material->set("water_wake", visible ? wake->getPlace(options.origin) : std::array<float, 8>{});
        wakeWritten = visible;
    }
}

void Water3D::see(const RenderWorld3D::View& view) {
    if (!state->kit->isRunning()) {
        return;
    }

    const std::uint64_t frame = state->kit->getPrograms().getFrame();
    if (std::exchange(state->seen, frame) != frame) {
        state->viewer = view.viewer;
    }
}

// Every view of a frame draws the same water, so it moves with the first one. The time of the frame before stays the one that it showed, so its motion vectors end with the frame after it stops.
void Water3D::prepare(RenderWorld3D& world) {
    if (!state->kit->isRunning() || state->frame == state->kit->getPrograms().getFrame()) {
        return;
    }

    const Options& options = state->options;
    const double time = options.time.value_or(world.getTime());
    const std::pair times{time, state->shown.value_or(time)};
    const bool drawn = state->moveDetail(time);
    state->writeDetail(drawn);
    if (std::exchange(state->flowChanged, false)) {
        state->flow = WaterFlow3D(state->kit->getPrograms().getDevice(), options.flow);
        WaterUniforms3D::writeFlow(*state->options.material, state->flow);
    }

    state->moveWake(times.first - times.second);
    state->writeWake();
    if (state->changed || state->written != times) {
        WaterUniforms3D::writeWaves(*state->options.material, options.waves, static_cast<float>(times.first), static_cast<float>(times.second), options.origin);
        state->written = times;
    }

    if (state->changed) {
        WaterUniforms3D::writePushers(*state->options.material, options.pushers);
        WaterUniforms3D::writeExclusions(*state->options.material, options.exclusions);
    }

    state->frame = state->kit->getPrograms().getFrame();
    state->shown = time;
    state->changed = false;
}

// The waves stay where they were, while the pushers and the boxes move with the world around them.
void Water3D::shiftOrigin(const math::DVec3& offset) {
    Options& options = state->options;
    options.origin += offset;
    for (Pusher& pusher : options.pushers) {
        pusher.center = offset.rebase(pusher.center);
    }

    for (math::Obb3D& box : options.exclusions) {
        box.center = offset.rebase(box.center);
    }

    options.flow.center = offset.rebase(options.flow.center);
    if (options.wakeCenter) {
        options.wakeCenter = offset.rebase(*options.wakeCenter);
    }

    state->viewer = offset.rebase(state->viewer);
    state->flowChanged = true;
    state->changed = true;
}

void Water3D::leave(RenderWorld3D&) noexcept {
    state->frame.reset();
    state->shown.reset();
}

} // namespace haylen::graphics3d
