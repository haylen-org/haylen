#include "haylen/3d/graphics/Water3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "3d/graphics/ObliqueView3D.hpp"
#include "3d/graphics/Underwater3D.hpp"
#include "3d/graphics/WaterCaustics3D.hpp"
#include "3d/graphics/WaterDetail3D.hpp"
#include "3d/graphics/WaterFlow3D.hpp"
#include "3d/graphics/WaterKit3D.hpp"
#include "3d/graphics/WaterMirror3D.hpp"
#include "3d/graphics/WaterUniforms3D.hpp"
#include "3d/graphics/WaterWake3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"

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

    // Tells the shader what the water mirrors, with the views of the frame that see the world mirrored.
    void writeReflections();

    // The sentence that says why the water mirrors the sky alone though the options ask for more, or an empty one.
    [[nodiscard]] std::string_view findReflectionRefusal() const noexcept;

    // Gives the caustics of the time to the world and has the frame draw them before its views, or takes them back.
    void moveCaustics(const Water3D& water, RenderWorld3D& world, double time);

    // Finds the places of the instances of the water again once a material of the world changed.
    void findPlaces(const RenderWorld3D& world);

    // Whether a view reaches a visible instance of the water in its world.
    [[nodiscard]] bool isInSight(const RenderWorld3D::View& view);

    // Whether the mesh of a visible instance of the water in the world lies over a point, seen from straight above.
    [[nodiscard]] bool covers(const RenderWorld3D& world, math::Vec3 point);

    std::shared_ptr<WaterKit3D> kit;
    Options options;
    std::unique_ptr<WaterDetail3D> detail;
    std::unique_ptr<WaterWake3D> wake;
    std::unique_ptr<WaterMirror3D> mirror;
    std::shared_ptr<WaterCaustics3D> caustics;
    std::shared_ptr<Underwater3D> underwater;
    WaterFlow3D flow;

    // The frame that the water moved in last, the time that it showed then, and the times that its uniforms hold.
    std::optional<std::uint64_t> frame;
    std::optional<double> shown;
    std::optional<std::pair<double, double>> written;

    // The places in the world of the instances that draw the material, and the version of the materials of the world that they were found at.
    std::vector<std::size_t> places;
    std::optional<std::uint64_t> placesVersion;

    // Where the camera of the first view of the frame stood, the frame of that view, and whether a frame showed the water before anything pushed it.
    math::Vec3 viewer{};
    std::optional<std::uint64_t> seen;

    // Whether a view of that frame reaches under the lowest trough of the long waves, where the caustics show.
    bool seenBelow = false;

    // The frame whose views the mirror draws.
    std::optional<std::uint64_t> mirrored;
    bool settled = false;

    // Whether another water of the world shows its caustics, so this one shows none.
    bool outshone = false;
    std::array<float, 4> reflectionWritten{};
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

    if (!std::isfinite(value.reflectionScale) || value.reflectionScale < 0.1F || value.reflectionScale > 1.0F) {
        throw std::invalid_argument("The \"reflectionScale\" of the water must be a number from 0.1 to 1.");
    }

    const int texels = value.causticsSize;
    if (texels != 128 && texels != 256 && texels != kMaxCausticsSize) {
        throw std::invalid_argument(std::format("The \"causticsSize\" of the water is 128, 256 or 512 texels, not {}.", texels));
    }

    if (!std::isfinite(value.causticsArea) || value.causticsArea <= 0.0F || !std::isfinite(value.causticsDepth) || value.causticsDepth <= 0.0F) {
        throw std::invalid_argument("The \"causticsArea\" and the \"causticsDepth\" of the water must be finite numbers of meters above 0.");
    }

    WaterUniforms3D::checkShader(*value.material);
    state->kit = std::move(sharedKit);
    state->options.material = std::move(value.material);
    state->options.detailSize = size;
    state->options.foamLife = value.foamLife;
    state->options.wakeSize = side;
    state->options.wakeArea = value.wakeArea;
    state->options.wakeLife = value.wakeLife;
    state->options.reflectionScale = value.reflectionScale;
    state->options.reflectionLayers = value.reflectionLayers;
    state->options.causticsSize = texels;
    state->options.causticsArea = value.causticsArea;
    state->options.causticsDepth = value.causticsDepth;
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
    setLevel(value.level);
    setReflections(value.reflections);
    setCaustics(value.caustics);
    setUnderwater(value.underwater);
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
    WaterFlow3D::check(value, state->kit->getMaxTextureSize());
    state->options.flow = std::move(value);
    state->flowChanged = true;
}

void Water3D::setWakeCenter(std::optional<math::Vec3> value) {
    if (value && !value->isFinite()) {
        throw std::invalid_argument("The \"wakeCenter\" of the water must be a finite place.");
    }

    state->options.wakeCenter = value;
}

void Water3D::setLevel(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The \"level\" of the water must be a finite height.");
    }

    state->options.level = value;
}

void Water3D::setReflections(Reflections value) noexcept {
    state->options.reflections = value;
    if (value != Reflections::Planar && state->mirror) {
        state->mirror.reset();
        state->options.material->setTexture("water_mirror", {});
    }
}

void Water3D::setCaustics(bool value) noexcept {
    state->options.caustics = value;
}

void Water3D::setUnderwater(bool value) noexcept {
    state->options.underwater = value;
}

float Water3D::getDetailHeight() const noexcept {
    const Options& options = state->options;
    const bool draws = options.spectrum && options.detailSize > 0 && !state->kit->getRefusal(Feature::Detail);
    return draws ? options.spectrum->getDetailHeight() : 0.0F;
}

ViewEffect3D::Support Water3D::getSupport(Feature feature) const {
    if (feature == Feature::Reflections) {
        const std::string_view refusal = state->findReflectionRefusal();
        return refusal.empty() ? ViewEffect3D::Support{} : ViewEffect3D::Support{.state = ViewEffect3D::Support::State::Unsupported, .reason = std::string(refusal)};
    }

    if (const std::optional<std::string>& refusal = state->kit->getRefusal(feature)) {
        const bool missing = feature == Feature::Caustics || feature == Feature::Underwater;
        return {.state = missing ? ViewEffect3D::Support::State::Unsupported : ViewEffect3D::Support::State::Fallback, .reason = *refusal};
    }

    if (feature == Feature::Caustics && state->outshone) {
        return {.state = ViewEffect3D::Support::State::Unsupported, .reason = std::string(WaterKit3D::kOutshone)};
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

    if (!kit->hasShaders()) {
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

std::string_view Water3D::State::findReflectionRefusal() const noexcept {
    switch (options.reflections) {
    case Reflections::Sky:
        break;
    case Reflections::Screen:
        if (options.material->getOptions().transmission > 0.0F) {
            return kit->getScreenRefusal();
        }

        return "The water mirrors the sky alone, since only a material with a \"transmission\" above 0 reads the view that the reflections of the screen search. Give the material of the water a transmission, or set \"reflections\" to \"planar\".";
    case Reflections::Planar:
        return kit->getMirrorRefusal();
    }

    return {};
}

void Water3D::State::writeReflections() {
    const std::string_view refusal = findReflectionRefusal();
    if (!refusal.empty()) {
        kit->noteReflections(refusal);
    }

    // A mirror that no view of the frame drew keeps the views of an earlier frame, which this one leaves out.
    const bool current = mirror && mirrored == kit->getPrograms().getFrame() && mirror->getViews() > 0;
    if (current) {
        options.material->setTexture("water_mirror", mirror->getTarget().getTexture());
        options.material->set("water_mirrors", mirror->getRows());
    }

    const auto mirrors = static_cast<float>(refusal.empty() ? options.reflections : Reflections::Sky);
    const std::array<float, 4> values{mirrors, current ? static_cast<float>(mirror->getViews()) : 0.0F, 0.0F, 0.0F};
    if (reflectionWritten != values) {
        options.material->set("water_reflection", values);
        reflectionWritten = values;
    }
}

// The lines start under the lowest trough of the long waves, so no water takes its own. Another water of the world that gives it caustics keeps them until it stops.
void Water3D::State::moveCaustics(const Water3D& water, RenderWorld3D& world, double time) {
    if (!options.caustics) {
        if (caustics) {
            world.setCaustics(water, std::nullopt);
            caustics.reset();
        }

        outshone = false;
        return;
    }

    if (kit->getRefusal(Feature::Caustics)) {
        kit->noteRefusal(Feature::Caustics);
        return;
    }

    if (!kit->hasShaders()) {
        return;
    }

    if (!caustics) {
        caustics = std::make_shared<WaterCaustics3D>(kit->makeCaustics(options.causticsSize, options.causticsArea));
    }

    outshone = !world.setCaustics(water, RenderWorld3D::Caustics{.picture = caustics->getPicture(), .scale = WaterCaustics3D::kScale, .area = options.causticsArea, .offset = caustics->getOffset(options.origin), .level = options.level, .start = options.level - options.waves.getMaxHeight(), .focus = options.causticsDepth});
    if (outshone) {
        kit->noteOutshone();
        return;
    }

    // The views of a frame that all end above the water show none of its caustics.
    const bool unseen = seen == kit->getPrograms().getFrame() && !seenBelow;
    if (unseen || caustics->holds(time)) {
        return;
    }

    // The frame still takes the pixels of its textures while the parts of a world prepare, and no pass may run before those, so the picture draws in the first steps of the frame. The step keeps the caustics, since the water may leave before the frame draws.
    graphics::Device& device = kit->getPrograms().getDevice();
    graphics::FrameComposer& composer = kit->getPrograms().getComposer();
    composer.getRenderGraph().addStep("haylen-watercaustics3d", [drawn = caustics, &device, &composer, time](const graphics::RenderGraph&) { drawn->draw(device, composer, time); });
}

void Water3D::State::findPlaces(const RenderWorld3D& world) {
    if (placesVersion == world.getMaterialsVersion()) {
        return;
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    places.clear();
    for (std::size_t place = 0; place < instances.materials.size(); ++place) {
        if (std::ranges::find(instances.materials[place], *options.material) != instances.materials[place].end()) {
            places.push_back(place);
        }
    }

    placesVersion = world.getMaterialsVersion();
}

// The bounds are the ones that the view culls its instances by, so the answer never leaves out water that the view draws.
bool Water3D::State::isInSight(const RenderWorld3D::View& view) {
    findPlaces(*view.world);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Camera3D& camera = view.camera;
    const math::Mat4 viewProjection = camera.getProjectionMatrix(view.pixels, math::Mat4::DepthRange::ZeroToOne, false) * camera.getViewMatrix();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, math::Mat4::DepthRange::ZeroToOne);
    // clang-format off
    return std::ranges::any_of(places, [&instances, &camera, &frustum](std::size_t place) {
        const bool shown = instances.visible[place] != 0 && (instances.layers[place] & camera.layers) != 0;
        const bool reached = instances.culled[place] == 0 || frustum.classify(instances.bounds[place]) != math::Frustum3D::Containment::Outside;
        return shown && reached;
    });
    // clang-format on
}

bool Water3D::State::covers(const RenderWorld3D& world, math::Vec3 point) {
    findPlaces(world);
    const RenderWorld3D::Instances instances = world.getInstances();
    for (const std::size_t place : places) {
        if (instances.visible[place] == 0) {
            continue;
        }

        const math::Sphere3D& bounds = instances.bounds[place];
        const math::Vec3 radius{bounds.radius, bounds.radius, bounds.radius};
        const math::Box3D box = instances.batches[place].batched ? math::Box3D{bounds.center - radius, bounds.center + radius} : instances.meshes[place].getBox().transformed(instances.transforms[place]);
        if (point.x >= box.min.x && point.x <= box.max.x && point.z >= box.min.z && point.z <= box.max.z) {
            return true;
        }
    }

    return false;
}

// The waves, the wakes and what pushes the water may lift it over a lens that stands above the level.
Water3D::Effect Water3D::getEffect(const RenderWorld3D& world, const RenderWorld3D::View& view) {
    constexpr float kMargin = 0.1F;
    const Options& options = state->options;
    const Camera3D& camera = view.camera;
    const bool whole = camera.clear != Camera3D::Clear::Depth && camera.clear != Camera3D::Clear::None && camera.projection != Camera3D::Projection::Orthographic;
    if (!state->kit->isRunning() || !options.underwater || view.hidden || !whole) {
        return {};
    }

    float waves = options.waves.getMaxHeight() + getDetailHeight() + kMargin;
    for (const Pusher& pusher : options.pushers) {
        waves += pusher.depth;
    }

    const float reach = waves + Underwater3D::kLensReach * camera.nearPlane;
    const math::Vec3 eye = camera.position;
    const bool kept = std::ranges::any_of(options.exclusions, [eye](const math::Obb3D& box) { return box.contains(eye); });
    if (eye.y >= options.level + reach || kept || !state->covers(world, eye)) {
        return {};
    }

    if (state->kit->getRefusal(Feature::Underwater)) {
        state->kit->noteRefusal(Feature::Underwater);
        return {};
    }

    if (!state->underwater) {
        state->underwater = std::make_shared<Underwater3D>(state->kit->getPrograms().getDevice());
    }

    state->underwater->setWater(*options.material, options.level, waves);
    return {.name = "underwater", .value = state->underwater, .revision = state->underwater->getRevision(eye.y <= options.level - reach)};
}

void Water3D::precede(Renderer3D& renderer, const RenderWorld3D::View& view) {
    const Options& options = state->options;
    if (!state->kit->isRunning() || options.reflections != Reflections::Planar || !state->kit->getMirrorRefusal().empty() || !state->isInSight(view)) {
        return;
    }

    if (!state->mirror) {
        state->mirror = std::make_unique<WaterMirror3D>(state->kit->getPrograms().getDevice(), state->kit->getPrograms().getComposer());
    }

    const std::uint64_t frame = state->kit->getPrograms().getFrame();
    if (std::exchange(state->mirrored, frame) != frame) {
        state->mirror->begin();
    }

    state->mirror->draw(renderer, view, {.level = options.level, .depth = options.waves.getMaxHeight(), .scale = options.reflectionScale, .layers = options.reflectionLayers, .water = *options.material});
}

void Water3D::see(const RenderWorld3D::View& view) {
    if (!state->kit->isRunning()) {
        return;
    }

    const std::uint64_t frame = state->kit->getPrograms().getFrame();
    if (std::exchange(state->seen, frame) != frame) {
        state->viewer = view.viewer;
        state->seenBelow = false;
    }

    if (!state->options.caustics || state->seenBelow) {
        return;
    }

    // The eyes of a stereo view stand beside its camera, so such a view counts as one that reaches the water.
    const Options& options = state->options;
    Camera3D under = view.camera;
    under.obliquePlane = math::Plane3D::fromPoint(-math::Vec3::up(), {0.0F, options.level - options.waves.getMaxHeight(), 0.0F});
    state->seenBelow = view.camera.stereo || ObliqueView3D::reachesPlane(under, view.pixels);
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
    state->writeReflections();
    state->moveCaustics(*this, world, time);
    if (state->changed || state->written != times) {
        WaterUniforms3D::writeWaves(*state->options.material, options.waves, times.first, times.second, options.origin);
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

    options.level = offset.rebase(math::Vec3{0.0F, options.level, 0.0F}).y;
    state->viewer = offset.rebase(state->viewer);
    state->flowChanged = true;
    state->changed = true;
}

void Water3D::leave(RenderWorld3D&) noexcept {
    state->frame.reset();
    state->shown.reset();
    state->outshone = false;
    state->placesVersion.reset();
}

} // namespace haylen::graphics3d
