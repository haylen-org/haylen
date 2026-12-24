#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {
class Ui;
}

namespace haylen::graphics3d {

// The pointers of the screen that the GUIs of the screen leave, which it casts into the worlds through the cameras of the views on the screen that show a part that hears them, such as a panel or the nodes with a `pointer3d` component. It hears the views of a frame as they draw and casts through them from the next frame on, also the pointers that rest while the camera or a part moves under them.
class WorldPointers3D final {
  public:
    WorldPointers3D(core::Engine& owner, ui::Ui& interface, core::Lifetime lifetime);
    ~WorldPointers3D() = default;

    WorldPointers3D(const WorldPointers3D&) = delete;
    WorldPointers3D& operator=(const WorldPointers3D&) = delete;

    // Leaves the UI before it ends.
    void stop() noexcept;

    // Keeps a view on the screen that shows a part that hears pointers, for the pointers of the frames that follow. A view on no screen keeps nothing.
    void noticeView(const RenderWorld3D::View& view);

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
        explicit Pointers(WorldPointers3D& owner) noexcept : world(owner) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return kGuiOrder - 1;
        }
        [[nodiscard]] bool hitTest(math::Vec2 point) const override;
        bool handlePointer(const ui::PointerEvent& event) override;
        [[nodiscard]] bool isUsingPointer(bool held) const override;
        [[nodiscard]] bool isUsingWheel(bool held) const override;
        [[nodiscard]] bool isUsingPress(const ui::PointerEvent& down) const override;

      private:
        WorldPointers3D& world;
    };

    struct ScreenView {
        std::weak_ptr<RenderWorld3D> world;
        Camera3D camera;
        math::Rect2D destination{};
        int order = 0;

        // The place of the view among those that the frame drew, which orders the views of one order.
        std::size_t place = 0;

        // The origin of the world that the camera stands at.
        math::DVec3 origin{};
    };

    // The views of a frame in slots that the next frame reuses.
    struct Views {
        std::vector<ScreenView> slots;
        std::size_t count = 0;
    };

    // A pointer whose press a world took, which goes on through the view of that world and order, with its last event and the ray that it cast.
    struct Press {
        ui::PointerEvent event;
        std::weak_ptr<RenderWorld3D> world;
        int order = 0;
        math::Ray3D ray{};
        input::MouseButton button = input::MouseButton::Left;
    };

    // What a pointer that rests on the screen meets first in a view.
    struct Sight {
        const RenderWorld3D* world = nullptr;
        MeshInstance3D instance{};
        std::uint32_t copy = 0;
        math::Vec3 point{};

        friend bool operator==(const Sight&, const Sight&) = default;
    };

    // Casts a pointer and returns the world that took it, or null.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> cast(const ui::PointerEvent& event);
    [[nodiscard]] bool castInto(const ScreenView& view, const ui::PointerEvent& event, math::Vec2 point);
    [[nodiscard]] static bool covers(const ScreenView& view, math::Vec2 point);
    void leaveOthers(const RenderWorld3D* taker, std::optional<math::Vec2> point, const ui::PointerEvent& event);
    [[nodiscard]] std::shared_ptr<RenderWorld3D> continuePress(std::size_t index, const ui::PointerEvent& event, math::Vec2 point);
    [[nodiscard]] const ScreenView* findView(const Press& press) const;
    [[nodiscard]] RenderWorld3D::RaycastOptions getReach(const ScreenView& view) const;

    // Whether the event is one of a locked mouse, which has no place on the screen, so the app aims with it through `RenderWorld3D::point`.
    [[nodiscard]] bool isLocked(const ui::PointerEvent& event) const;

    // Hands the layer a pointer, and keeps the mouse or a pen that hovers with the world that took it.
    bool hear(const ui::PointerEvent& event);
    [[nodiscard]] bool isKept(ui::PointerEvent::Kind kind, bool held) const;

    // Moves the cameras of the views that show to the origins that their worlds took since, so a pointer casts where the person sees it.
    void followOrigins();
    void followPresses();
    void followHover();
    void lookUnder(math::Vec2 point);

    core::Engine* engine;
    ui::Ui* ui;
    std::shared_ptr<Pointers> pointers;
    Views drawing;
    Views shown;
    std::vector<Press> presses;

    // The last event of the mouse or of a pen that hovers, the world that took it, and what it meets in each view under it.
    std::optional<ui::PointerEvent> hover;
    std::weak_ptr<RenderWorld3D> holder;
    std::vector<Sight> sights;
    std::vector<Sight> seen;
    bool drew = false;
};

} // namespace haylen::graphics3d
