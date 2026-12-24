#include "haylen/3d/particles/Trail3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "3d/particles/ParticleKit3D.hpp"
#include "3d/particles/ParticleLook3D.hpp"
#include "3d/particles/RibbonMesh3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::particles3d {

Trail3D::Trail3D(Options settings, std::shared_ptr<ParticleKit3D> sharedKit) : kit(std::move(sharedKit)), ribbon(std::make_unique<RibbonMesh3D>()) {
    check(settings);
    options = std::move(settings);
    points.resize(options.maxPoints);
}

Trail3D::~Trail3D() = default;

void Trail3D::check(const Options& settings) {
    if (settings.maxPoints < 2 || settings.maxPoints > kMaxPoints) {
        throw std::invalid_argument(std::format("A trail of 3D holds from 2 to {} points.", kMaxPoints));
    }

    // clang-format off
    const auto isAtLeastZero = [](float value) { return value >= 0.0F && std::isfinite(value); };
    const auto isAboveZero = [](float value) { return value > 0.0F && std::isfinite(value); };
    const bool finite = std::ranges::all_of(settings.colors, [](math::Color color) {
        return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
    });
    // clang-format on
    if (!isAboveZero(settings.lifetime) || !isAtLeastZero(settings.minDistance) || !isAtLeastZero(settings.widthStart) || !isAtLeastZero(settings.widthEnd) || settings.colors.empty() || !finite) {
        throw std::invalid_argument("A trail of 3D needs a positive lifetime, a minimum distance and widths of at least 0 and at least one color of finite numbers.");
    }

    ParticleLook3D::checkTimes(settings.colorTimes, settings.colors.size());
    if (!isAboveZero(settings.tileLength) || !settings.alignment.isFinite() || settings.alignment.isZero()) {
        throw std::invalid_argument("A trail of 3D needs a positive tile length and an alignment that is a finite vector with a length above 0.");
    }

    if (settings.blend == graphics3d::Material3D::Blend::Custom || !isAtLeastZero(settings.softDistance)) {
        throw std::invalid_argument("A trail of 3D needs a soft distance of at least 0 meters and one of the blends \"normal\", \"additive\", \"subtractive\", \"multiply\" and \"premultiplied\".");
    }

    if (settings.renderOrder < graphics3d::Material3D::kMinRenderOrder || settings.renderOrder > graphics3d::Material3D::kMaxRenderOrder) {
        throw std::invalid_argument(std::format("The render order of a trail of 3D must be from {} to {}.", graphics3d::Material3D::kMinRenderOrder, graphics3d::Material3D::kMaxRenderOrder));
    }

    if (settings.texture.isValid() && settings.texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument("A trail of 3D needs a flat texture.");
    }

    // A texture that stops at its edge smears the pixels of that edge over every repeat after the first.
    if (settings.textureMode == TextureMode::Tile && settings.texture.isValid()) {
        const graphics::Texture::Wrap wrap = settings.texture.getOptions().wrapU;
        if (wrap != graphics::Texture::Wrap::Repeat && wrap != graphics::Texture::Wrap::Mirror) {
            const std::string_view label = settings.texture.getLabel();
            const std::string name = label.empty() ? std::string("The texture") : std::format("The texture \"{}\"", label);
            throw std::invalid_argument(std::format("{} does not repeat, so a trail of 3D cannot tile it. Load the texture with the option \"wrap\" set to \"repeat\" or \"mirror\".", name));
        }
    }
}

const Trail3D::Point& Trail3D::at(std::size_t index) const noexcept {
    return points[(newest + index) % points.size()];
}

math::Vec3 Trail3D::getPoint(std::size_t index) const {
    if (index >= count) {
        throw std::out_of_range("The trail has no point at that index.");
    }

    return at(index).position;
}

void Trail3D::setPosition(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The position of a trail must be finite.");
    }

    position = value;
}

void Trail3D::teleport(math::Vec3 value) {
    setPosition(value);
    lifted = true;
}

void Trail3D::setEmitting(bool value) noexcept {
    lifted = lifted || (value && !emits);
    emits = value;
}

void Trail3D::setOptions(Options value) {
    check(value);
    if (value.maxPoints != points.size()) {
        std::vector<Point> kept(value.maxPoints);
        count = std::min(count, kept.size());
        for (std::size_t index = 0; index < count; ++index) {
            kept[index] = at(index);
        }

        points = std::move(kept);
        newest = 0;
    }

    options = std::move(value);
    material.reset();
    stale = true;
}

void Trail3D::update(float deltaSeconds) {
    if (!(deltaSeconds >= 0.0F && std::isfinite(deltaSeconds))) {
        throw std::invalid_argument("The time of an update of a trail must be a finite number of seconds of 0 or more.");
    }

    const bool shown = count > 0;
    for (Point& point : points) {
        point.age += deltaSeconds;
    }

    while (count > 0 && at(count - 1).age >= options.lifetime) {
        --count;
    }

    if (emits) {
        lead();
    }

    stale = stale || shown || count > 0;
}

// The newest point follows the position, and once it lies past the minimum distance from the point behind it, it stays and a new head starts there.
void Trail3D::lead() {
    if (count == 0) {
        points[newest] = {.position = position};
        count = 1;
    } else if (lifted) {
        extend({.position = position, .way = at(0).way, .starts = true});
        extend({.position = position, .way = at(0).way});
    }

    lifted = false;

    // A single point is the one that stays, and a head starts from it.
    if (count == 1) {
        extend(at(0));
    }

    const Point& anchor = at(1);
    const math::Vec3 moved = position - anchor.position;
    const Point head{.position = position, .way = anchor.way + moved.getLength()};
    const bool leaves = moved.getLengthSquared() >= options.minDistance * options.minDistance;
    points[newest] = head;
    if (leaves) {
        extend(head);
    }
}

void Trail3D::extend(Point head) noexcept {
    newest = (newest + points.size() - 1) % points.size();
    points[newest] = head;
    count = std::min(count + 1, points.size());
}

void Trail3D::clear() noexcept {
    count = 0;
    stale = true;
}

void Trail3D::write() {
    ribbon->clear();
    ribbon->start(options.facing == Facing::Aligned ? std::optional(options.alignment.getNormalized()) : std::nullopt);
    const bool tiles = options.textureMode == TextureMode::Tile;
    const float tail = count > 0 ? at(count - 1).way : 0.0F;
    const float length = count > 0 ? at(0).way - tail : 0.0F;

    // The texture of a tiled ribbon counts from a whole number of tiles near its tail, so its coordinates stay small however far the trail went.
    const float base = tiles ? std::floor(tail / options.tileLength) : 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        const Point& point = at(index);
        const float life = std::clamp(point.age / options.lifetime, 0.0F, 1.0F);
        const float eased = options.widthCurve.isLinear() ? life : options.widthCurve.apply(life);
        const float width = std::max(options.widthStart + (options.widthEnd - options.widthStart) * eased, 0.0F);
        const float stretched = length > 0.0F ? (point.way - tail) / length : 0.0F;
        const float along = tiles ? point.way / options.tileLength - base : stretched;
        ribbon->add({.position = point.position, .width = width, .color = ParticleLook3D::blend(options.colors, options.colorTimes, life), .along = along});
        if (point.starts) {
            ribbon->endLine();
        }
    }

    ribbon->upload(kit->getDevice());
}

void Trail3D::show(graphics3d::RenderWorld3D& world) {
    world.remove(instance);
    material = kit->getMaterial({.surface = ParticleKit3D::Surface::Ribbon, .blend = options.blend, .lit = options.lit, .softDistance = options.softDistance, .renderOrder = options.renderOrder}, options.texture);
    ribbon->reserve(kit->getDevice(), 1, points.size() * RibbonMesh3D::kRoomPerPoint);
    graphics3d::RenderWorld3D::InstanceOptions shown;
    shown.mesh = ribbon->getMesh();
    shown.materials = {*material};
    shown.layers = options.layers;
    shown.castsShadows = false;
    shown.visible = false;
    instance = world.add(shown);
}

void Trail3D::prepare(graphics3d::RenderWorld3D& world) {
    if (!kit || !kit->isRunning()) {
        return;
    }

    if (!material || !instance.isValid()) {
        show(world);
        stale = true;
    }

    if (stale) {
        write();
        world.teleport(instance, math::Mat4::identity());
        world.setVisible(instance, !ribbon->isEmpty());
        stale = false;
    }
}

bool Trail3D::owns(graphics3d::MeshInstance3D shown) const noexcept {
    return instance.isValid() && shown == instance;
}

void Trail3D::shiftOrigin(const math::DVec3& offset) {
    position = offset.rebase(position);
    for (Point& point : points) {
        point.position = offset.rebase(point.position);
    }

    stale = true;
}

void Trail3D::leave(graphics3d::RenderWorld3D& world) noexcept {
    world.remove(instance);
    instance = {};
}

} // namespace haylen::particles3d
