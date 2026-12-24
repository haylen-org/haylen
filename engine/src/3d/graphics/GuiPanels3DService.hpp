#pragma once

#include <cstdint>
#include <memory>

#include "haylen/3d/graphics/GuiPanels3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/SurfacesClient.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Graphics3DPlugin;
class GuiPanel3D;

// The provider of `haylen.graphics3d.GuiPanels3D`, which finds the panel of the component `guiPanel3d` of a node and shares its surface through the surfaces of the UI, where plugins of any language mount their GUIs.
class GuiPanels3DService final : public GuiPanels3DProvider {
  public:
    explicit GuiPanels3DService(const Graphics3DPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose worlds hold the nodes, and the surfaces of the UI, which are absent in an app without it, once the plugin starts.
    void start(core::Engine& owner, ui::SurfacesClient uiSurfaces) noexcept;

    [[nodiscard]] HaylenHandle getSurface(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override;
    [[nodiscard]] GuiPanels3DClient::Hit findPoint(std::uint64_t tree, std::uint64_t node, math::Vec3 origin, math::Vec3 direction) override;
    [[nodiscard]] math::Vec3 getWorldPoint(std::uint64_t tree, std::uint64_t node, math::Vec2 point) override;

  private:
    [[nodiscard]] std::shared_ptr<GuiPanel3D> find(std::uint64_t tree, std::uint64_t node) const;

    const Graphics3DPlugin& plugin;
    core::Engine* engine = nullptr;
    ui::SurfacesClient surfaces;
};

} // namespace haylen::graphics3d
