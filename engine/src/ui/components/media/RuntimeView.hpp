#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "platform/Touches.hpp"

namespace haylen::platform {
class EmbeddedRuntime;
}

namespace haylen::ui {

class RuntimeFocus;

// Shows an embedded app of the app around it, which `runtime` names by its number, with its picture fit, clipped and aligned in the view, and hands it the input of the player that lands on the view: the mouse, fingers and pens in pixels of its surface, the wheel over it, and while the view has the focus the keys, text and gamepads, which then reach neither the UI around the view nor the game. Losing the focus releases every key, button and finger that went down in the app. The view takes the size of the app or sizes the app to itself, shows the cursor that the app asks for, and keeps the back button of the platform and the keys and actions that its `keys` and `actions` name for the app around it, so the person always has a way out of the app.
class RuntimeView final : public Component {
  public:
    // How the view and the surface of the app fit: the app takes the size, density and safe area of the view, or the app keeps its size and its picture fits the view whole, fills it with what spills over hidden, or stretches to it.
    enum class Fit : std::uint8_t {
        Resize,
        Contain,
        Cover,
        Fill,
    };

    static void describe(KindBuilder<RuntimeView>& builder);

    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool takesHoverAndWheel() const noexcept override;
    [[nodiscard]] bool holdsKeysAndGamepads() const noexcept override {
        return focused;
    }

    [[nodiscard]] bool answersAccept() const noexcept override {
        return true;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool usesFocusDirection(FocusDirection) const noexcept override {
        return focused;
    }

    void handlePointer(InputContext& input, const PointerEvent& event) override;
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void drawingStopped(Context& context) override;
    void saveKeptState(NodeStateStore::State& state) const override;
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    // Finds the app that `runtime` names, and forgets what the view knew of the app before it once it names another one.
    [[nodiscard]] std::shared_ptr<platform::EmbeddedRuntime> findApp(Context& context);
    [[nodiscard]] std::shared_ptr<platform::EmbeddedRuntime> getApp() const;

    // Gives the app the size, density and safe area of the view, in the points and pixels of the screen.
    static void resizeApp(Context& context, platform::EmbeddedRuntime& app, const math::Rect2D& bounds);
    [[nodiscard]] math::Rect2D getPicture(const math::Rect2D& bounds, bool rightToLeft) const noexcept;
    void followFocus(Context& context, const std::shared_ptr<platform::EmbeddedRuntime>& app, const math::Rect2D& bounds);

    [[nodiscard]] math::Vec2 toSurface(const platform::EmbeddedRuntime& app, math::Vec2 framebufferPosition) const noexcept;
    void sendTouch(platform::EmbeddedRuntime& app, const PointerEvent& event, math::Vec2 position);
    void sendMouse(platform::EmbeddedRuntime& app, const PointerEvent& event, math::Vec2 position);

    // Lets go of the input of the app, and tells the app that the mouse left the view and forgets the fingers on it.
    void leave();
    void forgetPointers();

    int runtime = 0;
    Fit fit = Fit::Resize;
    Alignment alignX = Alignment::Center;
    Alignment alignY = Alignment::Center;

    std::weak_ptr<platform::EmbeddedRuntime> app;
    std::uint64_t appId = 0;
    std::shared_ptr<RuntimeFocus> focus;
    bool focused = false;
    graphics::Texture picture;
    math::Vec2 natural;
    std::string title;

    // Where the picture of the app lies on the screen in framebuffer pixels, the last place of the mouse over it in pixels of its surface, and the fingers on it.
    math::Rect2D placement;
    std::optional<math::Vec2> mouse;
    platform::Touches touches;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::RuntimeView::Fit> : EnumTable<haylen::ui::RuntimeView::Fit> {
    static constexpr std::array<Entry, 4> kNames{{{"resize", Value::Resize}, {"contain", Value::Contain}, {"cover", Value::Cover}, {"fill", Value::Fill}}};
};

} // namespace haylen::core
