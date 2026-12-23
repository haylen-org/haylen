#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {
class Surface;
class Ui;
} // namespace haylen::ui

namespace haylen::graphics3d {

class BillboardKit3D;
class GuiPanel3D;

// The panels of the world of an engine: the views on the screen that show them, through whose cameras it casts the pointers of the screen that the GUIs of the screen leave, and the turn between the frames in which they take the resolution that the views showed them at.
class GuiPanels3D final {
  public:
    GuiPanels3D(core::Engine& owner, ui::Ui& interface, std::shared_ptr<BillboardKit3D> sharedKit, core::Lifetime lifetime);
    ~GuiPanels3D() = default;

    GuiPanels3D(const GuiPanels3D&) = delete;
    GuiPanels3D& operator=(const GuiPanels3D&) = delete;

    // Leaves the UI before it ends. A panel that a script still holds shows its last image and hears no pointer.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return ui != nullptr;
    }

    [[nodiscard]] ui::Ui& getUi() const noexcept {
        return *ui;
    }
    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }
    [[nodiscard]] BillboardKit3D& getKit() const noexcept {
        return *kit;
    }

    void add(GuiPanel3D& panel);
    void remove(const GuiPanel3D& panel) noexcept;

    // Keeps a view on the screen that shows a panel, for the pointers of the frames that follow.
    void noticeView(const RenderWorld3D::View& view);

    // Moves the keys to the surface of a panel whose GUIs took a press, until a press lands anywhere else.
    void focus(const ui::Surface& surface);

    // Keeps an app that redraws on change drawing, for a frame that shows something that moves or ends by itself.
    void keepMoving() noexcept {
        moving = true;
    }

    // Tells the panels that the frame drew its views, and returns whether each panel that they show drew its GUIs in the frame, which one that no view showed in the frame before does only in the next.
    [[nodiscard]] bool endViews() noexcept {
        drew = true;
        return !std::exchange(stale, false);
    }

    // Tells that a view shows a panel whose GUIs do not draw in the frame.
    void noticeStale() noexcept {
        stale = true;
    }

    // Lets the panels follow the views of the last frame that drew, before the UI takes its input, and returns whether a frame must show what changed.
    bool settle();

    // The number of the frame of views that draws now.
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }

  private:
    // Takes the pointers that the GUIs of the screen leave, right under them.
    class Pointers final : public ui::Layer {
      public:
        explicit Pointers(GuiPanels3D& owner) noexcept : panels(owner) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return kGuiOrder - 1;
        }
        [[nodiscard]] bool hitTest(math::Vec2 point) const override;
        bool handlePointer(const ui::PointerEvent& event) override;
        [[nodiscard]] bool isUsingPointer(bool held) const override;

      private:
        GuiPanels3D& panels;
    };

    // Hears every press before the GUIs of the screen do, which gives the keys that a press moved to a panel back to the screen.
    class Presses final : public ui::Layer {
      public:
        explicit Presses(GuiPanels3D& owner) noexcept : panels(owner) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return kGuiOrder + 1;
        }
        [[nodiscard]] bool hitTest(math::Vec2 point) const override;
        bool handlePointer(const ui::PointerEvent& event) override;

      private:
        GuiPanels3D& panels;
    };

    struct ScreenView {
        std::weak_ptr<RenderWorld3D> world;
        Camera3D camera;
        math::Rect2D destination{};
        int order = 0;
    };

    // The views of a frame in slots that the next frame reuses.
    struct Views {
        std::vector<ScreenView> slots;
        std::size_t count = 0;
    };

    // A pointer whose press a world took, which goes on through the view of that world and order.
    struct Press {
        ui::PointerEvent::Device device{};
        std::uint64_t id = 0;
        std::weak_ptr<RenderWorld3D> world;
        int order = 0;
    };

    bool cast(const ui::PointerEvent& event);
    [[nodiscard]] static bool castInto(const ScreenView& view, const ui::PointerEvent& event, math::Vec2 point);
    [[nodiscard]] static bool covers(const ScreenView& view, math::Vec2 point);
    void leaveOthers(const RenderWorld3D* taker, std::optional<math::Vec2> point, const ui::PointerEvent& event);
    bool continuePress(std::size_t index, const ui::PointerEvent& event, math::Vec2 point);

    core::Engine* engine;
    ui::Ui* ui;
    std::shared_ptr<BillboardKit3D> kit;
    std::shared_ptr<Pointers> pointers;
    std::shared_ptr<Presses> watcher;
    std::vector<GuiPanel3D*> panels;
    Views drawing;
    Views shown;
    std::vector<Press> presses;
    const ui::Surface* focused = nullptr;
    std::uint64_t frame = 1;
    bool hovering = false;
    bool drew = false;
    bool moving = false;
    bool stale = false;
};

} // namespace haylen::graphics3d
