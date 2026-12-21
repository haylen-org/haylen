#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/TargetId.hpp"

namespace haylen::ui {

// Keeps the overlays that float over the GUIs, such as the list of a combo box, a menu, a context menu or a picker, in the order they opened, so the last one lies on top. A component opens its overlay by a key of its own and draws it every frame it stays open, and the collector closes an overlay whose component stopped drawing it. An overlay closes with a press outside it, which presses nothing under it, with cancel, which closes the one on top, or when its component closes it, and the focus then goes back to where it was before the overlay opened.
class OverlayCollector final {
  public:
    // An open overlay: its key, the target that held the focus when it opened, and the frame and window it drew in the last frame.
    struct Entry {
        TargetId key = 0;
        TargetId returnFocus = 0;
        math::Rect frame;
        std::uint32_t window = 0;
        bool drawn = false;
    };

    // Opens an overlay above the open ones, which hands the focus back to `returnFocus` once it closes. Opening an open overlay changes nothing.
    void open(TargetId key, TargetId returnFocus);

    // Closes an overlay and every overlay that opened above it. Returns whether it was open.
    bool close(TargetId key);
    bool closeTop();
    void clear() noexcept;

    [[nodiscard]] bool isOpen(TargetId key) const noexcept;
    [[nodiscard]] bool isEmpty() const noexcept {
        return entries.empty();
    }
    [[nodiscard]] std::span<const Entry> getEntries() const noexcept {
        return entries;
    }
    [[nodiscard]] std::optional<TargetId> getTop() const noexcept;

    // Records where an open overlay drew in this frame, which a press and the pointer find it by in the next one.
    void cover(TargetId key, const math::Rect& frame, std::uint32_t window);

    // Closes the overlays that did not draw in the frame that ends, since their component hid or went away.
    void endFrame();

    // Whether a window of the last frame holds an open overlay, or a point lies on one.
    [[nodiscard]] bool isOverlayWindow(std::uint32_t window) const noexcept;
    [[nodiscard]] bool contains(math::Vec2 point) const noexcept;

    // Closes the overlays on top that a press at a point lies outside of, and returns whether the press lies outside every overlay that was open, so it presses nothing under them.
    bool dismissAt(math::Vec2 point);

    // Takes the target that the focus goes back to since an overlay closed.
    [[nodiscard]] std::optional<TargetId> takeReturnFocus() noexcept;

  private:
    void closeFrom(std::size_t index);

    std::vector<Entry> entries;
    std::optional<TargetId> returning;
};

} // namespace haylen::ui
