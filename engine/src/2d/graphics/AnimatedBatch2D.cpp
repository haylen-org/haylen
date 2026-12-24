#include "haylen/2d/graphics/AnimatedBatch2D.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "core/IndexRemoval.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::graphics2d {

void AnimatedBatch2D::describe(core::TypeBuilder<AnimatedBatch2D>& type) {
    type.name("AnimatedBatch2D");
}

AnimatedBatch2D::AnimatedBatch2D(graphics::Texture image) : batch(std::move(image)) {
    if (!batch.getTexture().isValid()) {
        throw std::invalid_argument("An animated batch needs a texture.");
    }

    animator.onFrame = [this](std::size_t index) { show(index); };
}

void AnimatedBatch2D::addAnimation(std::string name, animation2d::SpriteAnimation2D animation) {
    if (name.empty() || animation.frames.empty() || !(animation.texture == batch.getTexture())) {
        throw std::invalid_argument("An animation of an animated batch needs a name, at least one frame and the texture of the batch.");
    }

    animator.addAnimation(std::move(name), std::move(animation));
}

void AnimatedBatch2D::check(std::size_t index) const {
    if (index >= scales.size()) {
        throw std::out_of_range("Animated batch index is out of range.");
    }
}

std::size_t AnimatedBatch2D::add(const SpriteInstance2D& sprite, std::string_view animation, float speed) {
    const std::size_t index = animator.add(animation, speed);

    // A batch that cannot take the sprite leaves the animator as it was.
    try {
        static_cast<void>(batch.add(sprite));
    } catch (...) {
        animator.remove(index);
        throw;
    }

    scales.push_back(math::Vec2{1.0F, 1.0F});
    show(index);
    return index;
}

void AnimatedBatch2D::remove(std::size_t index) {
    check(index);
    batch.remove(index);
    animator.remove(index);
    scales.erase(scales.begin() + static_cast<std::ptrdiff_t>(index));
}

void AnimatedBatch2D::remove(std::span<const std::uint32_t> indices) {
    batch.remove(indices);
    animator.remove(indices);
    core::IndexRemoval::apply(scales, indices);
}

void AnimatedBatch2D::clear() noexcept {
    batch.clear();
    animator.clear();
    scales.clear();
}

void AnimatedBatch2D::reserve(std::size_t count) {
    batch.reserve(count);
    animator.reserve(count);
    scales.reserve(count);
}

math::Vec2 AnimatedBatch2D::getScale(std::size_t index) const {
    check(index);
    return scales[index];
}

void AnimatedBatch2D::setScale(std::size_t index, math::Vec2 value) {
    check(index);
    scales[index] = value;
    show(index);
}

const SpriteInstance2D& AnimatedBatch2D::get(std::size_t index) const {
    return batch.get(index);
}

void AnimatedBatch2D::set(std::size_t index, const SpriteInstance2D& sprite) {
    check(index);
    batch.set(index, sprite);
    show(index);
}

void AnimatedBatch2D::setPartColors(std::size_t index, const PartColors2D& colors) {
    batch.setPartColors(index, colors);
}

PartColors2D AnimatedBatch2D::getPartColors(std::size_t index) const {
    return batch.getPartColors(index);
}

SpriteData2D AnimatedBatch2D::getData(std::size_t index) const {
    return batch.getData(index);
}

void AnimatedBatch2D::writeFields(std::span<const float> values, const SpriteLayout2D& layout, std::size_t first) {
    batch.writeFields(values, layout, first);
    const std::size_t end = std::min(scales.size(), first + layout.getCount(values));
    for (std::size_t index = first; index < end; ++index) {
        show(index);
    }
}

void AnimatedBatch2D::readFields(std::span<float> values, const SpriteLayout2D& layout, std::size_t first) const {
    batch.readFields(values, layout, first);
}

// The pivot of the frame, or the middle of its untrimmed frame, lands where the sprite stands, mirrored in the quad where the sprite flips.
void AnimatedBatch2D::show(std::size_t index) {
    const animation2d::SpriteFrame2D& frame = animator.getShownFrame(index);
    SpriteInstance2D sprite = batch.get(index);
    sprite.source = frame.source;
    sprite.size = frame.source.getSize() * scales[index];
    sprite.pivot = AtlasRegion2D(frame).getPivot({0.5F, 0.5F}, sprite.flip);
    batch.set(index, sprite);
}

void AnimatedBatch2D::draw(Renderer2D& renderer, const DrawOrder2D& order) const {
    batch.draw(renderer, order);
}

} // namespace haylen::graphics2d
