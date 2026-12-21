#pragma once

#include <cstdint>
#include <optional>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// Places a GUI on the screen in every frame from something the UI knows nothing of, such as a point of a 3D world that a camera sees, a body of a 2D world or a place on a map. A GUI that `Gui::setAnchor` anchors draws where its anchor says, at the size, opacity and order it says, instead of laying out in the safe area or the screen. The 3D renderer offers `graphics3d::Anchor3D`, and a plugin anchors GUIs to anything of its own by deriving from this class.
class GuiAnchor {
  public:
    // What the UI knows of the frame: the whole visible screen and the safe area in UI units, without the lift of the on-screen keyboard, the number of the frame, which grows by one each frame the UI draws, and its seconds of real time.
    struct Frame {
        math::Rect2D display{};
        math::Rect2D safe{};
        std::uint64_t number = 0;
        float seconds = 0.0F;
    };

    // Where the GUI goes in the frame: whether it shows, the point in UI units that its pivot sits on, the pivot as a share of its size from its top-left corner, so (0.5, 1) puts the middle of its bottom edge on the point, the scale it draws at around the pivot, its opacity and its distance from the viewer, by which nearer GUIs draw over farther ones. The GUI draws cut to its area, the part of the screen that the viewer covers, such as the part that a camera of a split screen covers, or the whole screen when the area is empty. A GUI clamped to the screen stays inside its area within the safe area, the whole safe area when the area is empty, and once its point leaves that area it slides along the edge toward the point, with an arrow that points at it when it asks for one. A point behind the viewer lies far past the edge in the direction the viewer would turn to see it. A leader joins the GUI to the point it names. An anchor that still moves by itself, such as one that fades, asks for the next frame.
    // A line from the pivot of the GUI to a point in UI units, such as the point of the world that a label lifted above it names, with a dot on the point, in its color or the text color of the theme without one, and its width in UI units. The UI draws it under the GUI while the GUI shows by its point, and none while the GUI slides along the edge of its area, where the arrow points instead.
    struct Leader {
        math::Vec2 point{};
        std::optional<math::Color> color{};
        float width = 1.5F;
    };

    struct Spot {
        bool visible = false;
        math::Vec2 point{};
        math::Vec2 pivot{0.5F, 1.0F};
        float scale = 1.0F;
        float opacity = 1.0F;
        float distance = 0.0F;
        bool clampToScreen = false;
        math::Rect2D area{};
        bool arrow = false;
        bool moving = false;
        std::optional<Leader> leader{};
    };

    GuiAnchor() = default;
    GuiAnchor(const GuiAnchor&) = delete;
    GuiAnchor& operator=(const GuiAnchor&) = delete;
    virtual ~GuiAnchor() = default;

    // Returns where the GUI goes in the frame, which the UI asks once or more in each frame it draws, always with the same frame number within one frame. It runs on the frame thread and must not allocate in a frame that shows what the frame before showed.
    [[nodiscard]] virtual Spot locate(const Frame& frame) = 0;
};

} // namespace haylen::ui
