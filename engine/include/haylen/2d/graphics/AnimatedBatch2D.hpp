#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/SpriteLayout2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::graphics2d {

class Renderer2D;

// A sprite batch whose sprites each play an animation of a shared set with their own time, speed and scale, which its `animation2d::BatchAnimator2D` advances in C++ without a call from scripts per sprite. Every frame a sprite comes to show writes its source, size and pivot into the batch, mirrored where the sprite flips, and the batch draws in one call. The animations of a batch share its texture. A batch stays where it was made, since its animator reports to it.
class AnimatedBatch2D final : public std::enable_shared_from_this<AnimatedBatch2D> {
  public:
    static void describe(core::TypeBuilder<AnimatedBatch2D>& type);

    explicit AnimatedBatch2D(graphics::Texture image);
    AnimatedBatch2D(const AnimatedBatch2D&) = delete;
    AnimatedBatch2D& operator=(const AnimatedBatch2D&) = delete;

    // Adds or replaces an animation of the animator. Throws `std::invalid_argument` for an animation of another texture, and for what the animator refuses.
    void addAnimation(std::string name, animation2d::SpriteAnimation2D animation);

    // Adds a sprite that plays an animation from its start, and returns its index. Throws `std::invalid_argument` for an animation the batch lacks.
    std::size_t add(const SpriteInstance2D& sprite, std::string_view animation, float speed = 1.0F);
    void remove(std::size_t index);

    // Removes many sprites in one pass, as `SpriteBatch2D::remove` does.
    void remove(std::span<const std::uint32_t> indices);
    void clear() noexcept;
    void reserve(std::size_t count);
    [[nodiscard]] std::size_t size() const noexcept {
        return scales.size();
    }

    // The animator that plays the animations of the sprites, whose members are the sprites of the batch.
    [[nodiscard]] animation2d::BatchAnimator2D& getAnimator() noexcept {
        return animator;
    }
    [[nodiscard]] const animation2d::BatchAnimator2D& getAnimator() const noexcept {
        return animator;
    }

    // The scale of the frames a sprite shows.
    [[nodiscard]] math::Vec2 getScale(std::size_t index) const;
    void setScale(std::size_t index, math::Vec2 value);

    // The place, rotation, colors and flips of a sprite, whose source, size and pivot the frames it shows write again.
    [[nodiscard]] const SpriteInstance2D& get(std::size_t index) const;
    void set(std::size_t index, const SpriteInstance2D& sprite);
    void setPartColors(std::size_t index, const PartColors2D& colors);
    [[nodiscard]] PartColors2D getPartColors(std::size_t index) const;
    [[nodiscard]] SpriteData2D getData(std::size_t index) const;
    void writeFields(std::span<const float> values, const SpriteLayout2D& layout, std::size_t first = 0);
    void readFields(std::span<float> values, const SpriteLayout2D& layout, std::size_t first = 0) const;

    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return batch.getTexture();
    }
    void draw(Renderer2D& renderer, const DrawOrder2D& order = {}) const;

  private:
    void check(std::size_t index) const;

    // Writes the frame a sprite shows into its sprite of the batch.
    void show(std::size_t index);

    SpriteBatch2D batch;
    animation2d::BatchAnimator2D animator;
    std::vector<math::Vec2> scales;
};

} // namespace haylen::graphics2d
