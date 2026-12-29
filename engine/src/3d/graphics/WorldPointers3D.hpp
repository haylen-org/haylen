#pragma once

#include <memory>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/PointerView.hpp"
#include "haylen/nodes/PointerWorld.hpp"
#include "haylen/nodes/ScreenPointers.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// Hands `nodes::ScreenPointers` the views of 3D on the screen that show a part that hears pointers, such as a panel or the nodes with a `pointer3d` component, through whose cameras it casts the pointers of the screen into the worlds.
class WorldPointers3D final {
  public:
    // The pointers of the screen are null in an app that leaves their plugin out, whose views then hear none.
    WorldPointers3D(core::Engine& owner, nodes::ScreenPointers* pointers) noexcept : engine(&owner), screen(pointers) {}

    // Lets go of the pointers of the screen as the plugin stops.
    void stop() noexcept;

    // Keeps a view on the screen that shows a part that hears pointers, for the pointers of the frames that follow. A view on no screen keeps nothing.
    void noticeView(const RenderWorld3D::View& view);

  private:
    // A view that the frame drew, with the origin of the world that its camera stands at.
    class ScreenView final : public nodes::PointerView {
      public:
        ScreenView(core::Engine& owner, const RenderWorld3D::View& view);

        void show(const RenderWorld3D::View& view);
        [[nodiscard]] bool shows(const RenderWorld3D::View& view) const;

        [[nodiscard]] std::shared_ptr<nodes::PointerWorld> getWorld() const override {
            return world.lock();
        }
        [[nodiscard]] int getOrder() const noexcept override {
            return order;
        }
        [[nodiscard]] bool covers(math::Vec2 point) const override;
        [[nodiscard]] Aim getAim(math::Vec2 point) const override;
        bool cast(const ui::PointerEvent& event, math::Vec2 point) override;
        [[nodiscard]] Sight look(math::Vec2 point) const override;

        // Moves the camera to the origin that the world took since, so a pointer casts where the person sees it.
        void follow() override;

      private:
        [[nodiscard]] RenderWorld3D::RaycastOptions getReach() const;

        core::Engine* engine;
        std::weak_ptr<RenderWorld3D> world;
        Camera3D camera;
        math::Rect2D destination{};
        int order = 0;
        math::DVec3 origin{};
    };

    core::Engine* engine;
    nodes::ScreenPointers* screen;

    // The views of the last frames, whose slots serve again once no pointer casts through them.
    std::vector<std::shared_ptr<ScreenView>> views;
};

} // namespace haylen::graphics3d
