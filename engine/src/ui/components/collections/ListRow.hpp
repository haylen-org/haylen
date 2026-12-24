#pragma once

#include <array>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

class Context;
class Painter;
struct ChoiceItem;

// The row every list-like kind draws: its item, the background for its state and the picture, text and caption of an item.
class ListRow final {
  public:
    // Runs the item of a row, whose focus ring rounds by the radius, or by half the control radius without one, and reports a press.
    static Widgets::Interaction interact(Context& context, const math::Rect2D& bounds, float radius = -1.0F);

    // Returns the radii of the background of a row: the radius at every corner, or without one half the control radius, with the corners near a rounded surface around the row concentric with it. The bounds lie in UI coordinates, where the surfaces around the row lie.
    [[nodiscard]] static std::array<float, 4> getRadii(Context& context, const math::Rect2D& bounds, float radius = -1.0F);

    // Paints the background of a row or a cell that is selected, held or hovered, with the selection over the other states, which a kind paints in its highlight.
    static void paintHighlight(Painter& painter, Context& context, const math::Rect2D& bounds, const InteractionState& state, bool selected, const std::array<float, 4>& radii);

    // Paints the picture, text and caption of an item inside a row.
    static void paintContent(Painter& painter, Context& context, const math::Rect2D& bounds, const ChoiceItem& item);

    // Returns the height of a list row, which grows with the text scale by a line of the captions too where the row holds one.
    [[nodiscard]] static float getHeight(Context& context, bool captioned);

    // Returns the width a row needs to show the picture, text and caption of an item whole.
    [[nodiscard]] static float measure(Context& context, const ChoiceItem& item);
};

} // namespace haylen::ui
