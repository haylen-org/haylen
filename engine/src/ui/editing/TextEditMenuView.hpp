#pragma once

#include <array>
#include <memory>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

class Context;
class GuiLayer;
class PointerRegion;

// Draws the edit menu of the field being edited above the GUIs where the system shows none for it: a row of commands over the selection for a finger, and a column of commands at the pointer for a right click. Each command is a pointer region, so a press on the menu neither ends nor moves the editing, and the command that the person picks reaches the field through the backend.
class TextEditMenuView final {
  public:
    TextEditMenuView(Context& drawingContext, GuiLayer& pointerLayer, TextSession& textSession);

    // Draws the menu, which keeps inside `screen`, in UI coordinates.
    void draw(const math::Rect2D& screen);

  private:
    // The texts of the commands, in the order of their values.
    static constexpr std::array<EngineTexts::Id, 4> kTexts{EngineTexts::Id::Cut, EngineTexts::Id::Copy, EngineTexts::Id::Paste, EngineTexts::Id::SelectAll};

    // Returns the frame of the menu of the size inside the screen: centered above the target of a row, or below it where the room above runs out, and hanging from the point of a column toward the end of the UI, or toward its start where the room runs out.
    [[nodiscard]] math::Rect2D place(const math::Rect2D& screen, math::Vec2 size, const TextSession::EditMenu& menu) const;

    Context& context;
    GuiLayer& layer;
    TextSession& session;
    std::array<std::shared_ptr<PointerRegion>, kTexts.size()> regions;

    // The surface of the menu, which takes the presses between the commands and the edge.
    std::shared_ptr<PointerRegion> surface;
};

} // namespace haylen::ui
