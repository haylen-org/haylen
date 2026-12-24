#include "haylen/3d/graphics/Sprite3D.hpp"

#include <cmath>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/graphics/BillboardInstance3D.hpp"
#include "3d/graphics/BillboardKit3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

struct Sprite3D::State {
    // The source of the frame, all of the texture for one without a size.
    [[nodiscard]] math::Rect2D getSource() const noexcept;

    // The size of the whole picture of the frame in its own pixels, and as the size of the options stretches it.
    [[nodiscard]] math::Vec2 getPictureSize() const noexcept;
    [[nodiscard]] math::Vec2 getDrawnSize() const noexcept;

    // The point of the picture at the origin of the transform, as a share of its size.
    [[nodiscard]] math::Vec2 getPivot() const noexcept;

    // The rectangle of the frame in a picture of the size of 1 around its pivot, with `y` up, so the frames of a sheet without trims share one quad.
    [[nodiscard]] math::Rect2D getQuad() const noexcept;

    // The corner of the frame in the texture and its size there, which a flip turns around.
    [[nodiscard]] math::Vec4 getRegion() const noexcept;

    std::shared_ptr<BillboardKit3D> kit;
    Options options;
    std::shared_ptr<const Material3D> material;
    BillboardInstance3D instance;
    bool changed = true;
};

math::Rect2D Sprite3D::State::getSource() const noexcept {
    const math::Rect2D& source = options.frame.source;
    return source.isEmpty() ? math::Rect2D{0.0F, 0.0F, options.texture.getSize().x, options.texture.getSize().y} : source;
}

math::Vec2 Sprite3D::State::getPictureSize() const noexcept {
    const math::Vec2 source = getSource().getSize();
    const math::Vec2 original = options.frame.originalSize;
    return {original.x > 0.0F ? original.x : source.x, original.y > 0.0F ? original.y : source.y};
}

math::Vec2 Sprite3D::State::getDrawnSize() const noexcept {
    const math::Vec2 picture = getPictureSize();
    return {options.size.x > 0.0F ? options.size.x : picture.x, options.size.y > 0.0F ? options.size.y : picture.y};
}

math::Vec2 Sprite3D::State::getPivot() const noexcept {
    if (!options.frame.pivot) {
        return options.pivot;
    }

    const math::Vec2 picture = getPictureSize();
    const math::Vec2 pivot{options.frame.pivot->x / picture.x, options.frame.pivot->y / picture.y};
    return {options.flipHorizontal ? 1.0F - pivot.x : pivot.x, options.flipVertical ? 1.0F - pivot.y : pivot.y};
}

math::Rect2D Sprite3D::State::getQuad() const noexcept {
    const math::Rect2D source = getSource();
    const math::Vec2 picture = getPictureSize();
    const math::Vec2 share{source.width / picture.x, source.height / picture.y};
    math::Vec2 corner{options.frame.offset.x / picture.x, options.frame.offset.y / picture.y};
    if (options.flipHorizontal) {
        corner.x = 1.0F - corner.x - share.x;
    }

    if (options.flipVertical) {
        corner.y = 1.0F - corner.y - share.y;
    }

    const math::Vec2 pivot = getPivot();
    return {corner.x - pivot.x, pivot.y - corner.y - share.y, share.x, share.y};
}

math::Vec4 Sprite3D::State::getRegion() const noexcept {
    const math::Rect2D source = getSource();
    const math::Vec2 size = options.texture.getSize();
    const math::Rect2D region{source.x / size.x, source.y / size.y, source.width / size.x, source.height / size.y};
    return {
        options.flipHorizontal ? region.getRight() : region.x,
        options.flipVertical ? region.getBottom() : region.y,
        options.flipHorizontal ? -region.width : region.width,
        options.flipVertical ? -region.height : region.height,
    };
}

Sprite3D::Sprite3D(std::shared_ptr<BillboardKit3D> sharedKit, Options value) : state(std::make_unique<State>()) {
    check(value);
    state->kit = std::move(sharedKit);
    state->options = std::move(value);
}

Sprite3D::~Sprite3D() = default;

const Sprite3D::Options& Sprite3D::getOptions() const noexcept {
    return state->options;
}

void Sprite3D::check(const Options& value) {
    if (!value.texture.isValid() || value.texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument("A sprite of 3D needs a flat texture.");
    }

    const Frame& frame = value.frame;
    const math::Vec2 size = value.texture.getSize();
    const bool inside = frame.source.x >= 0.0F && frame.source.y >= 0.0F && frame.source.getRight() <= size.x && frame.source.getBottom() <= size.y;
    if (!frame.source.isEmpty() && !inside) {
        throw std::invalid_argument("The source of the frame of a sprite of 3D must lie inside its texture.");
    }

    // clang-format off
    const auto isSize = [](math::Vec2 lengths) {
        return std::isfinite(lengths.x) && std::isfinite(lengths.y) && lengths.x >= 0.0F && lengths.y >= 0.0F;
    };
    // clang-format on
    if (!frame.offset.isFinite() || !isSize(frame.originalSize) || !isSize(value.size)) {
        throw std::invalid_argument("The offset of the frame of a sprite of 3D must be finite, and its original size and the size of the sprite must be finite numbers of 0 or more.");
    }

    if (!value.pivot.isFinite() || !std::isfinite(value.rotation) || (frame.pivot && !frame.pivot->isFinite())) {
        throw std::invalid_argument("The pivot and the rotation of a sprite of 3D must be finite numbers.");
    }

    if (!(value.alphaCutoff >= 0.0F && value.alphaCutoff <= 1.0F)) {
        throw std::invalid_argument("The alpha cutoff of a sprite of 3D must be from 0 to 1.");
    }

    value.billboard.check();
    math::ColorCheck::check(value.color, "color", "a sprite of 3D");
    RenderWorld3D::checkTransform(value.transform);
}

void Sprite3D::setOptions(Options value) {
    check(value);
    state->options = std::move(value);
    state->changed = true;
}

void Sprite3D::setFrame(const Frame& value) {
    Options changed = state->options;
    changed.frame = value;
    setOptions(std::move(changed));
}

void Sprite3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
    state->changed = true;
}

void Sprite3D::setColor(math::Color value) {
    math::ColorCheck::check(value, "color", "a sprite of 3D");
    state->options.color = value;
    state->changed = true;
}

math::Vec2 Sprite3D::getSize() const noexcept {
    return state->getDrawnSize() * state->options.billboard.getPixelSize();
}

// The turn joins the transform, since a billboard that faces the camera leans to the side as its transform does.
void Sprite3D::prepare(RenderWorld3D& world) {
    State& current = *state;
    if (!current.changed || !current.kit->isRunning()) {
        return;
    }

    const Options& options = current.options;
    const math::Vec2 size = getSize();
    const math::Mat4 placed = math::Mat4::compose({}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, options.rotation), {size.x, size.y, 1.0F});
    current.material = current.kit->getSpriteMaterial({.billboard = options.billboard, .alphaMode = options.alphaMode, .alphaCutoff = options.alphaCutoff}, options.texture);
    RenderWorld3D::InstanceOptions shown;
    shown.mesh = current.kit->getQuad(current.getQuad(), options.billboard);
    shown.transform = options.transform * placed;
    shown.tint = options.color;
    shown.customData = current.getRegion();
    current.instance.show(world, options.billboard, std::span(current.material.get(), 1), std::move(shown));
    current.changed = false;
}

bool Sprite3D::owns(MeshInstance3D instance) const noexcept {
    return state->instance.holds(instance);
}

std::optional<RenderWorld3D::Hit> Sprite3D::raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    std::optional<RenderWorld3D::Hit> hit = state->instance.raycast(world, state->options.billboard, state->getQuad(), ray, options);
    if (hit) {
        const math::Vec4 region = state->getRegion();
        hit->uv = {region.x + hit->uv.x * region.z, region.y + hit->uv.y * region.w};
    }

    return hit;
}

std::optional<MeshInstance3D> Sprite3D::findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    return state->instance.findInside(world, state->options.billboard, state->getQuad(), frustum, options);
}

void Sprite3D::shiftOrigin(const math::DVec3& offset) {
    setTransform(offset.rebase(state->options.transform));
}

void Sprite3D::leave(RenderWorld3D& world) noexcept {
    state->instance.remove(world);
    state->changed = true;
}

} // namespace haylen::graphics3d
