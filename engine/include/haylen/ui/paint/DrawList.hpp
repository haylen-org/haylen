#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"

namespace haylen::ui {

// What a node paints, in the coordinates of its layout, which a `ui::Painter` records and a `ui::DrawListPlayer` replays through the batch entry of the 2D renderer. Its draws are a 2D draw list whose marks place the children of the node between what it paints under and over them, its layers, and the clips that replace the clips around them. Clearing the list keeps its storage, so a node that records the same paint again allocates nothing.
class DrawList final {
  public:
    // The values of the marks of the draws: the place of the children, the start of a clip that replaces the clips around it and the end of that clip, and the place of each layer from `kFirstLayer` on.
    static constexpr std::uint32_t kChildren = 0;
    static constexpr std::uint32_t kReplaceClip = 1;
    static constexpr std::uint32_t kEndReplaceClip = 2;
    static constexpr std::uint32_t kFirstLayer = 16;

    // Forgets the draws and keeps the storage they used.
    void clear() noexcept {
        draws.clear();
    }
    [[nodiscard]] bool empty() const noexcept {
        return draws.empty();
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return draws.size();
    }
    [[nodiscard]] const graphics2d::DrawList2D& getDraws() const noexcept {
        return draws;
    }
    [[nodiscard]] graphics2d::DrawList2D& getDraws() noexcept {
        return draws;
    }

    // Returns the place of the mark of the children, or the size of the list when it has none, so the children draw over everything the node paints.
    [[nodiscard]] std::size_t findChildren() const noexcept;

    // Returns whether the list places a layer itself.
    [[nodiscard]] bool hasLayer(PaintLayer layer) const noexcept;

    // Returns the area that the draws paint in the coordinates of the list, as `graphics2d::DrawList2D::getBounds` measures it.
    [[nodiscard]] math::Rect2D getBounds() const {
        return draws.getBounds();
    }

    // The value of the mark of a layer, and the layer that a mark places, or none for a mark of another kind.
    [[nodiscard]] static std::uint32_t getLayerMark(PaintLayer layer) noexcept;
    [[nodiscard]] static std::optional<PaintLayer> findLayer(const graphics2d::DrawList2D::Mark& mark) noexcept;

  private:
    graphics2d::DrawList2D draws;
};

} // namespace haylen::ui
