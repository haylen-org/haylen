#pragma once

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::graphics3d {

// Counts what the views of a frame draw with less than the app asked for, and says each once in the log. It keeps the entries of earlier frames, so a frame that repeats allocates nothing.
class Degradations3D final {
  public:
    // Starts a frame, in which nothing drew with less yet.
    void begin() noexcept;

    // Counts what the frame draws with less, where an amount of 0 adds nothing, and logs the reason the first time.
    void add(Degradation3D::Kind kind, std::size_t amount, std::string_view reason, core::Log::Level level = core::Log::Level::Warning);

    // Counts what the frame draws with less, where an amount of 0 adds nothing, and returns whether the reason is new, for a caller that logs it in words of its own.
    [[nodiscard]] bool count(Degradation3D::Kind kind, std::string_view name, std::size_t amount, std::string_view reason);

    // What the frame counted so far, in the order it was first counted.
    [[nodiscard]] std::span<const Degradation3D> getEntries() const noexcept;

  private:
    // The entries of the frame come first, and those that only earlier frames counted follow them.
    std::vector<Degradation3D> entries;
    std::size_t shown = 0;
};

} // namespace haylen::graphics3d
