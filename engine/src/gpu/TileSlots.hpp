#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace haylen::gpu {

// The places of the tiles in the memory of a pool, which the devices whose graphics API asks for a place hand to the tiles of their images.
class TileSlots final {
  public:
    explicit TileSlots(int count) {
        free.reserve(static_cast<std::size_t>(count));
        for (int slot = count - 1; slot >= 0; --slot) {
            free.push_back(static_cast<std::uint32_t>(slot));
        }
    }

    // Takes a place, which must be there, as `SparseTiles::change` checks by the count of the free ones.
    [[nodiscard]] std::uint32_t take() noexcept {
        const std::uint32_t slot = free.back();
        free.pop_back();
        return slot;
    }

    // Gives a place back, in the room that it had.
    void give(std::uint32_t slot) noexcept {
        free.push_back(slot);
    }

    [[nodiscard]] int getFreeCount() const noexcept {
        return static_cast<int>(free.size());
    }

  private:
    std::vector<std::uint32_t> free;
};

} // namespace haylen::gpu
