#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/2d/animation/Skeleton.hpp"
#include "haylen/2d/animation/SkeletonData.hpp"
#include "haylen/2d/graphics/DrawOrder.hpp"
#include "haylen/2d/graphics/MeshVertex.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// Draws the pose of skeletons: every slot that shows a region or a mesh, in draw order, as meshes of the atlas texture, with regions as the quads of their frames placed by their bone and meshes skinned by the weights of their bones. Neighbouring slots of one blend mode share a draw. A skeleton renderer keeps its vertices between calls, so drawing allocates nothing once they have grown, and one renderer serves any number of skeletons.
class SkeletonRenderer2D final {
  public:
    void draw(Renderer2D& renderer, const animation2d::Skeleton& skeleton, const DrawOrder& order = {});

    // Returns the rectangle around every region and mesh of the last pose of the skeleton in the world, or the place of its root when it shows none.
    [[nodiscard]] math::Rect2D getBounds(const animation2d::Skeleton& skeleton);

  private:
    // Appends the world vertices of the attachment of a slot to the vertices of the draw.
    void appendSlot(const animation2d::Skeleton& skeleton, std::size_t slot);
    [[nodiscard]] static bool hasGeometry(const animation2d::SkeletonData::Attachment* attachment) noexcept;

    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> indices;
};

} // namespace haylen::graphics2d
