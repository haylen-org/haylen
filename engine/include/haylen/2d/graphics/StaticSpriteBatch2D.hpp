#pragma once

#include <cstddef>
#include <memory>
#include <utility>

#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

struct StaticBatchResource2D;

// Immutable GPU copy of many sprites that share one texture, drawn every frame without uploading instance data again.
class StaticSpriteBatch2D final {
  public:
    StaticSpriteBatch2D() = default;
    explicit StaticSpriteBatch2D(std::shared_ptr<StaticBatchResource2D> value) noexcept : resource(std::move(value)) {}

    [[nodiscard]] bool isValid() const noexcept {
        return resource != nullptr;
    }
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] math::Rect2D getBounds() const noexcept;
    [[nodiscard]] const graphics::Texture& getTexture() const noexcept;
    [[nodiscard]] const std::shared_ptr<StaticBatchResource2D>& getResource() const noexcept {
        return resource;
    }

  private:
    std::shared_ptr<StaticBatchResource2D> resource;
};

} // namespace haylen::graphics2d
