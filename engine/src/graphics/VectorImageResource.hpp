#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/VectorPicture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// What the handles of a vector image share: its picture, its size and the id that keys its rasters. The debug statistics count vector images apart.
class VectorImageResource final {
  public:
    explicit VectorImageResource(std::unique_ptr<const VectorPicture> value) noexcept;

    VectorImageResource(const VectorImageResource&) = delete;
    VectorImageResource& operator=(const VectorImageResource&) = delete;

    [[nodiscard]] const VectorPicture& getPicture() const noexcept {
        return *picture;
    }
    [[nodiscard]] math::Vec2 getSize() const noexcept {
        return size;
    }
    [[nodiscard]] std::uint32_t getId() const noexcept {
        return id;
    }

  private:
    static debug::ObjectCounter& counter;
    static std::atomic<std::uint32_t> nextId;

    std::unique_ptr<const VectorPicture> picture;
    math::Vec2 size;
    std::uint32_t id = nextId.fetch_add(1);
    debug::TrackedObject tracked{counter};
};

} // namespace haylen::graphics
