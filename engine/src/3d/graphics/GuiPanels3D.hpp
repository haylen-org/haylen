#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "haylen/core/Lifetime.hpp"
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
class WorldPointers3D;

// The panels of the world of an engine: the keys that a press on a panel moves to its surface, and the turn between the frames in which they take the resolution that the views showed them at.
class GuiPanels3D final {
  public:
    GuiPanels3D(core::Engine& owner, ui::Ui& interface, std::shared_ptr<BillboardKit3D> sharedKit, std::shared_ptr<WorldPointers3D> worldPointers, core::Lifetime lifetime);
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
    [[nodiscard]] WorldPointers3D& getPointers() const noexcept {
        return *pointers;
    }

    void add(GuiPanel3D& panel);
    void remove(const GuiPanel3D& panel) noexcept;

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

    core::Engine* engine;
    ui::Ui* ui;
    std::shared_ptr<BillboardKit3D> kit;
    std::shared_ptr<WorldPointers3D> pointers;
    std::shared_ptr<Presses> watcher;
    std::vector<GuiPanel3D*> panels;
    const ui::Surface* focused = nullptr;
    std::uint64_t frame = 1;
    bool drew = false;
    bool moving = false;
    bool stale = false;
};

} // namespace haylen::graphics3d
