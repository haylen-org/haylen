#include "haylen/3d/graphics/Volume3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "3d/graphics/FrustumCut3D.hpp"
#include "3d/graphics/PartInstance3D.hpp"
#include "3d/graphics/VolumeImage3D.hpp"
#include "3d/graphics/VolumeKit3D.hpp"
#include "3d/graphics/VolumeSpaces3D.hpp"
#include "3d/graphics/VolumeTables3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

struct Volume3D::State {
    // The part of a ray inside the volume in meters, with its start and its way through the box in shares of the sides.
    struct Way {
        math::Vec3 place;
        math::Vec3 along;
        float start = 0.0F;
        float end = 0.0F;

        [[nodiscard]] math::Vec3 at(float distance) const noexcept {
            return place + along * distance;
        }
    };

    // The matrix that takes the box of one meter to the world.
    [[nodiscard]] static math::Mat4 place(const math::Mat4& transform, math::Vec3 size) noexcept;
    [[nodiscard]] math::Vec3 getSize() const noexcept;

    [[nodiscard]] bool isShown() const noexcept;
    void refresh();
    void bindTextures();
    void writeLook();
    void writeDrift(double time);

    // Where the value of the data at a place of the box lies in the window.
    [[nodiscard]] float measure(math::Vec3 at) const noexcept;
    [[nodiscard]] std::optional<Way> enter(const math::Ray3D& ray, const math::Mat4& inverse) const noexcept;

    // The distance at which half of the light of the ray is gone.
    [[nodiscard]] std::optional<float> findHalf(const math::Ray3D& ray, const Way& way, const ClipPlanes3D& clip) const noexcept;
    [[nodiscard]] math::Vec3 findNormal(math::Vec3 at, const math::Mat4& inverse, math::Vec3 direction) const noexcept;

    std::shared_ptr<VolumeKit3D> kit;
    Options options;
    std::shared_ptr<VolumeImage3D> image;
    std::shared_ptr<VolumeTables3D> tables;
    Material3D material;
    PartInstance3D instance;

    // The version of the values whose empty space the tables hold, and the textures that the material reads.
    std::uint64_t builtVersion = 0;
    std::array<std::uint32_t, 3> bound{};
    bool spacesChanged = true;
    bool materialChanged = true;
    bool lookChanged = true;
};

math::Mat4 Volume3D::State::place(const math::Mat4& transform, math::Vec3 size) noexcept {
    return transform * math::Mat4::compose({}, math::Quat::identity(), size);
}

math::Vec3 Volume3D::State::getSize() const noexcept {
    if (options.size) {
        return *options.size;
    }

    if (!options.data) {
        return {1.0F, 1.0F, 1.0F};
    }

    const VolumeData3D::Size counts = options.data->getSize();
    const math::Vec3 cells{static_cast<float>(counts.width), static_cast<float>(counts.height), static_cast<float>(counts.depth)};
    return cells / std::max({cells.x, cells.y, cells.z});
}

// A volume that a scale of 0 flattens, or whose crop keeps nothing, shows nothing.
bool Volume3D::State::isShown() const noexcept {
    const math::Vec3 kept = options.crop.getSize();
    return options.data && options.visible && options.density > 0.0F && options.color.a > 0.0F && std::min({kept.x, kept.y, kept.z}) > 0.0F && options.transform.isInvertible();
}

void Volume3D::State::refresh() {
    if (spacesChanged || builtVersion != options.data->getVersion()) {
        tables->buildSpaces(*options.data, {.window = options.window, .noise = options.noise.amount});
        builtVersion = options.data->getVersion();
        spacesChanged = false;
    }

    if (tables->isEmpty()) {
        return;
    }

    image->send(kit->getDevice());
    tables->send(kit->getDevice());
    if (materialChanged) {
        if (material.isValid()) {
            material.setOptions(kit->makeMaterialOptions(options));
        } else {
            material = kit->makeMaterial(options);
        }

        materialChanged = false;
    }

    bindTextures();
    if (std::exchange(lookChanged, false)) {
        writeLook();
    }
}

void Volume3D::State::bindTextures() {
    const std::array<std::uint32_t, 3> current{image->getTexture().getId(), tables->getSpacesTexture().getId(), tables->getTransferTexture().getId()};
    if (current != bound) {
        material.setTexture("volume3d_values", image->getTexture());
        material.setTexture("volume3d_spaces", tables->getSpacesTexture());
        material.setTexture("volume3d_transfer", tables->getTransferTexture());
        bound = current;
    }
}

void Volume3D::State::writeLook() {
    const auto set = [this](std::string_view name, float x, float y, float z, float w) { material.set(name, std::array<float, 4>{x, y, z, w}); };
    const VolumeData3D::Size counts = options.data->getSize();
    const VolumeData3D::Size blocks = options.data->getBlockCounts();
    const float scale = 1.0F / (options.window.max - options.window.min);
    const math::Vec3 cells = getSize() * options.noise.frequency;
    set("volume_counts", static_cast<float>(counts.width), static_cast<float>(counts.height), static_cast<float>(counts.depth), options.density);
    set("volume_blocks", static_cast<float>(blocks.width), static_cast<float>(blocks.height), static_cast<float>(blocks.depth), static_cast<float>(options.data->getBlockSide()));
    set("volume_window", scale, -options.window.min * scale, options.emission, 0.0F);
    set("volume_march", options.stepSize, static_cast<float>(options.maxSteps), options.noise.amount, options.noise.gain);
    set("volume_noise", cells.x, cells.y, cells.z, static_cast<float>(options.noise.octaves));
    set("volume_crop_low", options.crop.min.x, options.crop.min.y, options.crop.min.z, 0.0F);
    set("volume_crop_high", options.crop.max.x, options.crop.max.y, options.crop.max.z, 0.0F);
}

// The noise repeats after so many cells, by which the drift stays small however long the world runs.
void Volume3D::State::writeDrift(double time) {
    constexpr double kRepeat = 1024.0;
    const Noise& noise = options.noise;
    const auto drift = [&noise, time](float speed) { return static_cast<float>(std::fmod(-static_cast<double>(speed) * static_cast<double>(noise.frequency) * time, kRepeat)); };
    material.set("volume_drift", std::array<float, 4>{drift(noise.speed.x), drift(noise.speed.y), drift(noise.speed.z), static_cast<float>(noise.seed)});
}

float Volume3D::State::measure(math::Vec3 at) const noexcept {
    return (options.data->sample(at) - options.window.min) / (options.window.max - options.window.min);
}

std::optional<Volume3D::State::Way> Volume3D::State::enter(const math::Ray3D& ray, const math::Mat4& inverse) const noexcept {
    Way way{.place = inverse.apply(ray.origin) + math::Vec3{0.5F, 0.5F, 0.5F}, .along = inverse.applyVector(ray.direction), .start = 0.0F, .end = ray.length};
    const std::array<std::array<float, 4>, 3> axes{{
        {way.place.x, way.along.x, options.crop.min.x, options.crop.max.x},
        {way.place.y, way.along.y, options.crop.min.y, options.crop.max.y},
        {way.place.z, way.along.z, options.crop.min.z, options.crop.max.z},
    }};
    for (const auto& [from, along, low, high] : axes) {
        if (along == 0.0F) {
            if (from < low || from > high) {
                return std::nullopt;
            }

            continue;
        }

        const float first = (low - from) / along;
        const float second = (high - from) / along;
        way.start = std::max(way.start, std::min(first, second));
        way.end = std::min(way.end, std::max(first, second));
    }

    return way.start < way.end ? std::optional(way) : std::nullopt;
}

std::optional<float> Volume3D::State::findHalf(const math::Ray3D& ray, const Way& way, const ClipPlanes3D& clip) const noexcept {
    const VolumeData3D::Size counts = options.data->getSize();
    const math::Vec3 cells{way.along.x * static_cast<float>(counts.width), way.along.y * static_cast<float>(counts.height), way.along.z * static_cast<float>(counts.depth)};
    const float step = std::max(options.stepSize / cells.getLength(), (way.end - way.start) / static_cast<float>(options.maxSteps));
    const float density = options.density * options.color.a;
    float taken = 0.0F;
    float from = way.start;
    float value = measure(way.at(from));
    while (from < way.end) {
        const float to = std::min(from + step, way.end);
        const float next = measure(way.at(to));
        if (clip.keeps(ray.at((from + to) * 0.5F))) {
            const float share = density * tables->getTransfer().average(value, next).w * (to - from);
            if (share > 0.0F && taken + share >= std::numbers::ln2_v<float>) {
                return from + (to - from) * ((std::numbers::ln2_v<float> - taken) / share);
            }

            taken += share;
        }

        // The last step ends at the end of the way, and a step too small for the numbers so far ends the search.
        if (to <= from) {
            return std::nullopt;
        }

        from = to;
        value = next;
    }

    return std::nullopt;
}

// The slope of the values goes through the inverse of the matrix to the world, as every normal does.
math::Vec3 Volume3D::State::findNormal(math::Vec3 at, const math::Mat4& inverse, math::Vec3 direction) const noexcept {
    const VolumeData3D::Size counts = options.data->getSize();
    const math::Vec3 cell{1.0F / static_cast<float>(counts.width), 1.0F / static_cast<float>(counts.height), 1.0F / static_cast<float>(counts.depth)};
    const auto change = [this, at](math::Vec3 offset) { return options.data->sample(at + offset) - options.data->sample(at - offset); };
    const math::Vec3 rise{change({cell.x, 0.0F, 0.0F}) / cell.x, change({0.0F, cell.y, 0.0F}) / cell.y, change({0.0F, 0.0F, cell.z}) / cell.z};
    const math::Vec3 turned{math::Vec3::dot(inverse.getColumn(0).getXyz(), rise), math::Vec3::dot(inverse.getColumn(1).getXyz(), rise), math::Vec3::dot(inverse.getColumn(2).getXyz(), rise)};
    const float length = turned.getLength();
    if (!(length > 0.0F && std::isfinite(length))) {
        return -direction;
    }

    const math::Vec3 normal = turned / length;
    return math::Vec3::dot(normal, direction) > 0.0F ? -normal : normal;
}

Volume3D::Volume3D(std::shared_ptr<VolumeKit3D> sharedKit, Options value) : state(std::make_unique<State>()) {
    state->kit = std::move(sharedKit);
    state->tables = state->kit->makeTables();
    state->tables->buildTransfer(state->options.transfer);
    setOptions(std::move(value));
}

Volume3D::~Volume3D() = default;

const Volume3D::Options& Volume3D::getOptions() const noexcept {
    return state->options;
}

math::Vec3 Volume3D::getSize() const noexcept {
    return state->getSize();
}

void Volume3D::check(std::span<const TransferPoint> value) {
    if (value.empty()) {
        throw std::invalid_argument("The transfer function of a volume needs at least one point with a value and a color.");
    }

    float before = 0.0F;
    for (const TransferPoint& point : value) {
        if (!(point.value >= before && point.value <= 1.0F)) {
            throw std::invalid_argument("The values of the points of a transfer function must run from 0 to 1 in their order.");
        }

        checkColor(point.color);
        before = point.value;
    }
}

void Volume3D::checkColor(math::Color value) {
    const auto isLight = [](float share) { return std::isfinite(share) && share >= 0.0F; };
    if (!isLight(value.r) || !isLight(value.g) || !isLight(value.b) || !(value.a >= 0.0F && value.a <= 1.0F)) {
        throw std::invalid_argument("A color of a volume needs finite numbers of 0 or more and an alpha from 0 to 1.");
    }
}

void Volume3D::check(math::FloatRange value) {
    if (!(std::isfinite(value.min) && std::isfinite(value.max) && value.max > value.min)) {
        throw std::invalid_argument("The window of a volume needs two finite values of its data, the second one above the first.");
    }
}

void Volume3D::check(const math::Box3D& value) {
    const auto fits = [](float low, float high) { return low >= 0.0F && low <= high && high <= 1.0F; };
    if (!fits(value.min.x, value.max.x) || !fits(value.min.y, value.max.y) || !fits(value.min.z, value.max.z)) {
        throw std::invalid_argument("The crop of a volume is a box inside the one from 0 to 1, in shares of the sides of the volume.");
    }
}

void Volume3D::check(const Noise& value) {
    if (!(value.amount >= 0.0F && value.amount <= 1.0F) || !(value.gain >= 0.0F && value.gain <= 1.0F)) {
        throw std::invalid_argument("The amount and the gain of the noise of a volume must be from 0 to 1.");
    }

    if (!(std::isfinite(value.frequency) && value.frequency > 0.0F) || !std::isfinite(value.speed.x) || !std::isfinite(value.speed.y) || !std::isfinite(value.speed.z)) {
        throw std::invalid_argument("The noise of a volume needs a finite frequency above 0 and a finite speed.");
    }

    if (value.octaves < 1 || value.octaves > kMaxNoiseOctaves) {
        throw std::invalid_argument(std::format("The noise of a volume has from 1 to {} octaves.", kMaxNoiseOctaves));
    }
}

void Volume3D::checkDensity(float value) {
    if (!(std::isfinite(value) && value >= 0.0F)) {
        throw std::invalid_argument("The density of a volume must be a finite number of 0 or more.");
    }
}

void Volume3D::check(const Options& value) {
    if (value.size && !(std::isfinite(value.size->x) && std::isfinite(value.size->y) && std::isfinite(value.size->z) && std::min({value.size->x, value.size->y, value.size->z}) > 0.0F)) {
        throw std::invalid_argument("The size of a volume must be three finite numbers of meters above 0. Leave it out for a longest side of one meter.");
    }

    check(value.transfer);
    check(value.window);
    check(value.crop);
    check(value.noise);
    checkDensity(value.density);
    checkColor(value.color);
    if (!(std::isfinite(value.emission) && value.emission >= 0.0F)) {
        throw std::invalid_argument("The emission of a volume must be a finite number of 0 or more.");
    }

    if (!(std::isfinite(value.stepSize) && value.stepSize > 0.0F) || value.maxSteps < 1 || value.maxSteps > kMaxSteps) {
        throw std::invalid_argument(std::format("A volume needs a step size above 0 and from 1 to {} steps at most.", kMaxSteps));
    }

    if (value.renderOrder < Material3D::kMinRenderOrder || value.renderOrder > Material3D::kMaxRenderOrder) {
        throw std::invalid_argument(std::format("The render order of a volume must be from {} to {}.", Material3D::kMinRenderOrder, Material3D::kMaxRenderOrder));
    }

    RenderWorld3D::checkTransform(value.transform);
}

void Volume3D::setOptions(Options value) {
    check(value);
    State& current = *state;
    const Options& old = current.options;
    if (value.data != old.data) {
        if (value.data && current.kit->isRunning()) {
            current.kit->check(*value.data);
        }

        current.image = value.data && current.kit->isRunning() ? current.kit->getImage(value.data) : nullptr;
        current.spacesChanged = true;
    }

    if (value.transfer != old.transfer) {
        current.tables->buildTransfer(value.transfer);
        current.spacesChanged = true;
    }

    current.spacesChanged = current.spacesChanged || value.window.min != old.window.min || value.window.max != old.window.max || value.noise.amount != old.noise.amount;
    current.materialChanged = current.materialChanged || value.lit != old.lit || value.toneMapped != old.toneMapped || value.fog != old.fog || value.renderOrder != old.renderOrder;
    current.lookChanged = true;
    current.options = std::move(value);
}

void Volume3D::setTransfer(std::span<const TransferPoint> value) {
    check(value);
    if (!std::ranges::equal(value, state->options.transfer)) {
        state->options.transfer.assign(value.begin(), value.end());
        state->tables->buildTransfer(value);
        state->spacesChanged = true;
    }
}

void Volume3D::setWindow(math::FloatRange value) {
    check(value);
    state->options.window = value;
    state->spacesChanged = true;
    state->lookChanged = true;
}

void Volume3D::setDensity(float value) {
    checkDensity(value);
    state->options.density = value;
    state->lookChanged = true;
}

void Volume3D::setCrop(const math::Box3D& value) {
    check(value);
    state->options.crop = value;
    state->lookChanged = true;
}

void Volume3D::setColor(math::Color value) {
    checkColor(value);
    state->options.color = value;
}

void Volume3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
}

ViewEffect3D::Support Volume3D::getSupport(Feature feature) {
    using Support = ViewEffect3D::Support;
    if (feature == Feature::PathTracing) {
        return {.state = Support::State::Fallback, .reason = "The paths of a traced view pass a volume by, so the view draws the volume over the traced image with its own lights."};
    }

    return {.state = Support::State::Unsupported, .reason = "A volume casts no shadow, neither on the surfaces around it nor on itself, while the shadows of the surfaces fall on it."};
}

void Volume3D::prepare(RenderWorld3D& world) {
    State& current = *state;
    if (!current.kit->isRunning()) {
        return;
    }

    if (!current.isShown()) {
        current.instance.remove(world);
        return;
    }

    current.refresh();
    if (current.tables->isEmpty()) {
        current.instance.remove(world);
        return;
    }

    const Options& options = current.options;
    const Noise& noise = options.noise;
    if (noise.amount > 0.0F) {
        current.writeDrift(world.getTime());
        if (noise.speed != math::Vec3{} && world.getTimeScale() > 0.0F) {
            current.kit->noteDrift();
        }
    }

    RenderWorld3D::InstanceOptions shown;
    shown.mesh = current.kit->getMesh();
    shown.transform = State::place(options.transform, current.getSize());
    shown.tint = options.color;
    shown.layers = options.layers;
    shown.castsShadows = false;
    shown.receivesShadows = options.receivesShadows;
    current.instance.show(world, std::span(&current.material, 1), std::move(shown));
}

bool Volume3D::owns(MeshInstance3D instance) const noexcept {
    return state->instance.holds(instance);
}

std::optional<RenderWorld3D::Hit> Volume3D::raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    const State& current = *state;
    if (!current.options.pickable || !current.instance.isReached(current.options.layers, true, options)) {
        return std::nullopt;
    }

    const MeshInstance3D instance = *current.instance.get();
    const math::Mat4 placed = world.getTransform(instance);
    if (!placed.isInvertible()) {
        return std::nullopt;
    }

    const math::Mat4 inverse = placed.getInverse();
    const std::optional<State::Way> way = current.enter(ray, inverse);
    const std::optional<float> distance = way ? current.findHalf(ray, *way, world.getClipPlanes(instance, 0, options.camera)) : std::nullopt;
    if (!distance) {
        return std::nullopt;
    }

    const math::Vec3 normal = current.findNormal(way->at(*distance), inverse, ray.direction);
    return RenderWorld3D::Hit{.instance = instance, .point = ray.at(*distance), .normal = normal, .smoothNormal = normal, .distance = *distance};
}

std::optional<MeshInstance3D> Volume3D::findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    const State& current = *state;
    if (!current.options.pickable || !current.instance.isReached(current.options.layers, true, options.reach)) {
        return std::nullopt;
    }

    // clang-format off
    const auto getCorner = [&crop = current.options.crop](std::uint32_t corner) {
        return math::Vec3{(corner & 1U) != 0 ? crop.max.x : crop.min.x, (corner & 2U) != 0 ? crop.max.y : crop.min.y, (corner & 4U) != 0 ? crop.max.z : crop.min.z} - math::Vec3{0.5F, 0.5F, 0.5F};
    };
    const auto getTriangle = [&getCorner](std::size_t index) {
        const auto& [a, b, c] = VolumeKit3D::kTriangles.at(index);
        return math::Triangle3D{getCorner(a), getCorner(b), getCorner(c)};
    };
    // clang-format on
    const MeshInstance3D instance = *current.instance.get();
    const bool reached = FrustumCut3D(frustum, world.getTransform(instance)).reaches(VolumeKit3D::kTriangles.size(), getTriangle, options.whole);
    return reached != options.inverted ? std::optional(instance) : std::nullopt;
}

void Volume3D::shiftOrigin(const math::DVec3& offset) {
    setTransform(offset.rebase(state->options.transform));
}

void Volume3D::leave(RenderWorld3D& world) noexcept {
    state->instance.remove(world);
}

} // namespace haylen::graphics3d
