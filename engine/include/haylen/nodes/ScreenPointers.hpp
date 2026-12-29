#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/PointerView.hpp"
#include "haylen/nodes/PointerWorld.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {
class Ui;
}

namespace haylen::nodes {

// The pointers of the screen that the GUIs of the screen leave, which it casts into what lies behind them through the views of the last frame, the canvases of 2D and the views of 3D alike, so the pointer reaches what the person sees on top. It hears the views of a frame as they draw and casts through them from the next frame on, also the pointers that rest while the camera or a node moves under them. It is a source-only service of the engine, and a renderer of a plugin adds views of its own the same way. An app without the UI hears no pointer of the screen here.
class ScreenPointers final {
  public:
    static constexpr std::string_view kService = "haylen.nodes.ScreenPointers";

    ScreenPointers() = default;
    ~ScreenPointers() = default;

    ScreenPointers(const ScreenPointers&) = delete;
    ScreenPointers& operator=(const ScreenPointers&) = delete;

    // Joins the layers of the UI, right under the GUIs of the app, until the lifetime ends, and leaves them.
    void start(core::Engine& owner, ui::Ui& interface, core::Lifetime lifetime);
    void stop() noexcept;

    // Keeps a view on the screen for the pointers of the frames that follow. The views of one order lie over each other in the order they arrive in.
    void add(std::shared_ptr<PointerView> view);

    // The view that arrived last in the frame that draws now, or null, so a renderer that hears of one view several times adds it once.
    [[nodiscard]] const PointerView* getLast() const noexcept {
        return drawing.empty() ? nullptr : drawing.back().get();
    }

    // Tells the pointers that the frame drew its views.
    void endViews() noexcept {
        drew = true;
    }

    // Lets the pointers follow the views of the last frame that drew, before the UI takes its input, and casts again those that rest on what moved.
    void settle();

  private:
    // Takes the pointers that the GUIs of the screen leave, right under them.
    class Pointers final : public ui::Layer {
      public:
        explicit Pointers(ScreenPointers& owner) noexcept : screen(owner) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return kGuiOrder - 1;
        }
        [[nodiscard]] bool hitTest(math::Vec2 point) const override;
        bool handlePointer(const ui::PointerEvent& event) override;
        [[nodiscard]] bool isUsingPointer(bool held) const override;
        [[nodiscard]] bool isUsingWheel(bool held) const override;
        [[nodiscard]] bool isUsingPress(const ui::PointerEvent& down) const override;

      private:
        ScreenPointers& screen;
    };

    using View = std::shared_ptr<PointerView>;
    using World = std::shared_ptr<PointerWorld>;

    // A pointer whose press a world took, which goes on through the view of that world and order, with its last event and where it aimed.
    struct Press {
        ui::PointerEvent event;
        std::weak_ptr<PointerWorld> world;
        int order = 0;
        PointerView::Aim aim{};
        input::MouseButton button = input::MouseButton::Left;
    };

    // Casts a pointer and returns the world that took it, or null.
    [[nodiscard]] World cast(const ui::PointerEvent& event);
    void leaveOthers(const PointerWorld* taker, std::optional<math::Vec2> point, const ui::PointerEvent& event);
    [[nodiscard]] World continuePress(std::size_t index, const ui::PointerEvent& event, math::Vec2 point);
    [[nodiscard]] View findView(const Press& press) const;
    [[nodiscard]] math::Vec2 getPoint(const ui::PointerEvent& event) const;

    // Whether the event is one of a locked mouse, which has no place on the screen, so the app aims with it itself.
    [[nodiscard]] bool isLocked(const ui::PointerEvent& event) const;

    // Hands the layer a pointer, and keeps the mouse or a pen that hovers with the world that took it.
    bool hear(const ui::PointerEvent& event);
    [[nodiscard]] bool isKept(ui::PointerEvent::Kind kind, bool held) const;

    void followPresses();
    void followHover();
    void lookUnder(math::Vec2 point);

    core::Engine* engine = nullptr;
    ui::Ui* ui = nullptr;
    std::shared_ptr<Pointers> pointers;
    std::vector<View> drawing;
    std::vector<View> shown;
    std::vector<Press> presses;

    // The last event of the mouse or of a pen that hovers, the world that took it, and what it meets in each view under it.
    std::optional<ui::PointerEvent> hover;
    std::weak_ptr<PointerWorld> holder;
    std::vector<PointerView::Sight> sights;
    std::vector<PointerView::Sight> seen;
    bool drew = false;
};

} // namespace haylen::nodes
