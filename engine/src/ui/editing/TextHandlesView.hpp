#pragma once

#include <array>
#include <memory>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "ui/editing/TextHandles.hpp"

namespace haylen::ui {

class Context;
class GuiLayer;
class Painter;
class PointerRegion;
class TextSession;

// Draws the handles of the field being edited above the GUIs, answers the fingers that drag them, and draws the loupe that magnifies the line under the finger while one drags. Each handle is a pointer region that claims its finger at once, so the areas around the field never scroll under a handle and the press never ends the editing.
class TextHandlesView final {
  public:
    // The handles take the look and the behavior of the system the app runs on.
    TextHandlesView(Context& drawingContext, GuiLayer& pointerLayer, TextSession& textSession, platform::SystemInfo::Os system);

    // Draws the handles and the loupe, which keeps inside `screen`, in UI coordinates.
    void draw(const math::Rect2D& screen);

  private:
    [[nodiscard]] static TextHandles::Style findStyle(platform::SystemInfo::Os system) noexcept;

    // A loupe keeps a light border around the line it shows, over a shadow of this share of the shadow of dialogs.
    static constexpr float kShadowLift = 0.6F;

    void follow(TextHandles::Handle handle, PointerRegion& region);
    void paintHandle(Painter& painter, const TextHandles::Shape& shape) const;
    void drawLoupe(const TextHandles::Loupe& loupe);

    Context& context;
    GuiLayer& layer;
    TextSession& session;
    std::array<std::shared_ptr<PointerRegion>, 3> regions;
};

} // namespace haylen::ui
