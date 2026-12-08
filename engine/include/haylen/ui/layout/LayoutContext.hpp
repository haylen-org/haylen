#pragma once

#include <cstdint>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"

namespace haylen::ui {

class Context;

// What a node reads while it measures and arranges: the context of the UI with its theme, fonts and direction, the counters of the frame and the pixel grid of the screen that the edges of every node land on.
class LayoutContext final {
  public:
    // A pass that is forced arranges every node it reaches, as when the area or the display of a GUI changed. The pass counts into the statistics of the frame of the context, lands on the pixels of its backend and reads the revision of its layout environment, so a measure taken under another revision is never reused.
    explicit LayoutContext(Context& ui, bool forcedPass = false) noexcept;

    [[nodiscard]] Context& getContext() const noexcept {
        return context;
    }
    [[nodiscard]] LayoutStats& getStats() const noexcept {
        return stats;
    }
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }
    [[nodiscard]] bool isForced() const noexcept {
        return forced;
    }

    // Rounds a position along an axis to the nearest pixel of the screen, in UI units.
    [[nodiscard]] float roundX(float value) const noexcept;
    [[nodiscard]] float roundY(float value) const noexcept;

    // Rounds a length along an axis up to the next pixel of the screen, in UI units.
    [[nodiscard]] float ceilX(float value) const noexcept;
    [[nodiscard]] float ceilY(float value) const noexcept;

    // Returns the rectangle whose edges lie on the nearest pixels, so two nodes that share an edge share the pixel too and no gap opens between them at a fractional scale.
    [[nodiscard]] math::Rect roundEdges(const math::Rect& rect) const noexcept;

    // Rounds a value in UI units to the nearest whole number of pixels, or up to the next one, for a grid of `pixels` pixels in each unit, and leaves it as it is on a grid without pixels.
    [[nodiscard]] static float roundTo(float value, float pixels) noexcept;
    [[nodiscard]] static float ceilTo(float value, float pixels) noexcept;

  private:
    Context& context;
    LayoutStats& stats;
    math::Vec2 density;
    std::uint64_t revision = 0;
    bool forced = false;
};

} // namespace haylen::ui
