#pragma once

#include <cstdint>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"

namespace haylen::ui {

class Context;

// What a node reads while it measures and arranges: the context of the UI with its theme, fonts and direction, the counters of the frame and the pixel grid of the screen that the edges of every node land on.
class LayoutContext final {
  public:
    // Which nodes a pass arranges: those that changed or got another rectangle, every node it reaches, as when the area or the display of a GUI changed, or every node before the frame draws, where each node that drew in the last frame reports the bounds it draws at next.
    enum class Pass : std::uint8_t {
        Changes,
        Whole,
        Ahead,
    };

    // The pass counts into the statistics of the frame of the context, lands on the pixels of its backend and reads the revision of its layout environment, so a measure taken under another revision is never reused.
    explicit LayoutContext(Context& ui, Pass kind = Pass::Changes) noexcept;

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
        return pass != Pass::Changes;
    }
    [[nodiscard]] bool isAhead() const noexcept {
        return pass == Pass::Ahead;
    }

    // Rounds a position along an axis to the nearest pixel of the screen, in UI units.
    [[nodiscard]] float roundX(float value) const noexcept;
    [[nodiscard]] float roundY(float value) const noexcept;

    // Rounds a length along an axis up to the next pixel of the screen, in UI units.
    [[nodiscard]] float ceilX(float value) const noexcept;
    [[nodiscard]] float ceilY(float value) const noexcept;

    // Rounds a length or a position along an axis down to the pixel of the screen it reaches, in UI units.
    [[nodiscard]] float floorX(float value) const noexcept;

    // Returns the width that a node with the padding across surely draws a content of the given width in. The arrange rounds the edges of a node, which may take the last fraction of a pixel of its width, so a node breaks the lines of its own text at this width, while the nodes it holds lie in the whole one and round their own edges.
    [[nodiscard]] float getDrawnWidth(float content, float padding) const noexcept;

    // Returns where a node of the given size starts in a span of its container by its alignment, where start and end across follow the direction of the UI. The place keeps its fraction of a pixel, since the arrange of the node rounds its edges, and a middle that lies as near to two pixels gives the first of them.
    [[nodiscard]] float alignX(Alignment alignment, float start, float span, float size) const noexcept;
    [[nodiscard]] float alignY(Alignment alignment, float start, float span, float size) const noexcept;

    // Returns the rectangle whose edges lie on the nearest pixels, so two nodes that share an edge share the pixel too and no gap opens between them at a fractional scale.
    [[nodiscard]] math::Rect2D roundEdges(const math::Rect2D& rect) const noexcept;

    // Rounds a value in UI units to the nearest whole number of pixels, up to the next one or down to the one it reaches, for a grid of `pixels` pixels in each unit, and leaves it as it is on a grid without pixels.
    [[nodiscard]] static float roundTo(float value, float pixels) noexcept;
    [[nodiscard]] static float ceilTo(float value, float pixels) noexcept;
    [[nodiscard]] static float floorTo(float value, float pixels) noexcept;

    // Returns the pixel where an extent of the given size starts in a span by its alignment, for a mark or a text that a node paints beside others, on a grid of `pixels` pixels in each unit.
    [[nodiscard]] static float alignTo(Alignment alignment, float start, float span, float size, float pixels) noexcept;

  private:
    // The share of a pixel under the middle between two pixels within which an edge counts as lying in the middle. The density of a screen, such as 25/24 pixels in a unit, and the sums of the edges in units carry the error of floats, so an edge that lies in the middle arrives a sliver under it or over it, and the slack stays far below what shows and far above that sliver.
    static constexpr float kPixelSlack = 1.0F / 64.0F;

    // Returns where an extent starts in the middle of a span, a sliver before a place in the middle between two pixels, so it rounds down to the first of them. An extent as long as the span keeps the edges of the span.
    [[nodiscard]] static float center(float start, float span, float size, float pixels) noexcept;

    // The count of pixels from which a float holds no fraction of one.
    static constexpr float kLongestFraction = 8388608.0F;

    Context& context;
    LayoutStats& stats;
    math::Vec2 density;
    std::uint64_t revision = 0;
    Pass pass = Pass::Changes;
};

} // namespace haylen::ui
