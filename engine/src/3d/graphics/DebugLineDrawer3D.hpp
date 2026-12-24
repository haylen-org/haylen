#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "3d/graphics/DebugLines3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowCache3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Fills the debug drawings of the views and draws their lines and their labels over them.
class DebugLineDrawer3D final {
  public:
    DebugLineDrawer3D(RendererState3D& state, const ShadowCache3D& cache) noexcept : shared(state), shadowCache(cache) {}

    void uploadDebugLines();
    void fillDrawings(const Renderer3D::DebugDrawer& mark, const DebugDraw3D& drawn);
    void prepareDebug(ViewState3D& view);

    // The drawers of the drawings `lights3d`, `bounds3d` and `shadows3d`. The shadows of a view are planned after its drawing filled, so the drawer only marks the view, and `gatherDebugLines` shows the volumes of its tiles of spot and point lights and tints its surfaces by the cascade of the sun that shades them.
    static void drawLights(DebugDraw3D& draw);
    static void drawBounds(DebugDraw3D& draw);
    void markShadows(const DebugDraw3D& draw);
    core::Connection addDebugDrawer(std::string name, Renderer3D::DebugDrawer drawer, core::Lifetime owner);
    void setDrawings(debug::DrawingsClient value, core::LifetimesClient lifetimes);
    void drawDebugLines(const ViewState3D& view, const graphics::FramePass& pass, const math::Rect2D& clip);
    void removeDebugDrawers();

    [[nodiscard]] const debug::DrawingsClient& getDrawings() const noexcept {
        return drawings;
    }

  private:
    // A drawer of a debug drawing of the views and the link of its connection, which joins the drawings of the debug plugin under the name of its drawing and draws only into the drawing of a view of its renderer, the one that `filling` names while the drawings fill it. It leaves the drawings once it disconnects or its owner ends, and a drawer that disconnects while it draws lives until its call returns.
    struct DebugDrawerEntry final : core::Connection::Link, debug::DrawerProvider, std::enable_shared_from_this<DebugDrawerEntry> {
        DebugLineDrawer3D* state = nullptr;
        std::string name;
        Renderer3D::DebugDrawer drawer;
        core::Lifetime owner;
        HaylenHandle handle = 0;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return state != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
        void draw(debug::DebugDrawClient target) override;
    };

    // The color of the drawing `bounds3d`.
    static constexpr math::Color kBoundsColor{0.48F, 0.74F, 1.0F, 1.0F};

    // The colors of the drawing of the shadows: the volume of a tile of a spot or point light, and the tint of each cascade of the sun from the nearest one.
    static constexpr math::Color kShadowVolumeColor{0.98F, 0.75F, 0.18F, 1.0F};
    static constexpr std::array<math::Color, ShadowPlanner3D::kCascades> kCascadeColors{{{0.95F, 0.25F, 0.25F, 0.3F}, {0.25F, 0.85F, 0.35F, 0.3F}, {0.30F, 0.50F, 1.0F, 0.3F}, {0.98F, 0.85F, 0.25F, 0.3F}}};

    void gatherDebugLines(ViewState3D& view);
    void postDebugLabels(const ViewState3D& view);

    // Takes every drawer out of the drawings that it joined.
    void leaveDrawings();

    RendererState3D& shared;
    const ShadowCache3D& shadowCache;

    // The drawers of the debug drawings of the views, the drawings of the debug plugin that they join under an owner of the renderer, the drawing of the view that the drawings fill, and the lines of the views of the frame with their shader.
    std::vector<std::shared_ptr<DebugDrawerEntry>> debugDrawers;
    debug::DrawingsClient drawings;
    core::LifetimesClient owners;
    HaylenOwner drawersOwner = 0;
    DebugDraw3D* filling = nullptr;
    DebugLines3D debugLines;
    std::optional<graphics::Shader> debugShader;
};

} // namespace haylen::graphics3d
