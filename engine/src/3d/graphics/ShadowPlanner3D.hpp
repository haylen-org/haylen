#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Frustum.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Plans the shadows of a view of the 3D renderer in one depth image, the shadow atlas: up to four cascades of one directional light in the left half of the atlas and sixteen tiles in its right half, one for each spot light and six for each point light, a face of a cube around it, with the casters of each tile and the block that the lit surfaces of the view read. The atlas is 4096 by 2048 texels, or half of that on a device whose images take fewer, and every method reads only the view it plans, so the views plan on the job system side by side.
class ShadowPlanner3D final {
  public:
    static constexpr std::size_t kMaxSpots = 16;
    static constexpr std::size_t kMaxTiles = static_cast<std::size_t>(RenderWorld3D::kMaxShadowCascades) + kMaxSpots;

    // The bits of the pipeline of a caster, past those of its mesh: an alpha mask, a base color texture and colors of the vertices that its alpha reads, and back faces that cast too.
    static constexpr std::uint32_t kMaskBit = 1;
    static constexpr std::uint32_t kTextureBit = 2;
    static constexpr std::uint32_t kColorBit = 4;
    static constexpr std::uint32_t kDoubleSidedBit = 8;

    // The bits of a caster whose mesh its skin bends and whose morph targets move it, past those of its mesh.
    static constexpr std::uint32_t kSkinBit = 1U << 12U;
    static constexpr std::uint32_t kMorphBit = 1U << 13U;

    // The block of the mesh program that holds the shadows of a view, laid out under the std140 rules as `haylen_surface_shadows` of `haylen/lighting3d.glsl`: the direction the camera looks along with the count of the cascades, the far distance of each cascade, the shadow distance with the scales of its fade and of the blend between cascades, the size of a texel of the atlas, and for each tile its lookup, the size of its texels with the biases of its light, and the rectangle that its lookups stay inside.
    struct Block {
        std::array<float, 4> forward{};
        std::array<float, 4> splits{};
        std::array<float, 4> fade{};
        std::array<float, 4> atlasTexel{};
        std::array<std::array<float, 16>, kMaxTiles> matrices{};
        std::array<std::array<float, 4>, kMaxTiles> tiles{};
        std::array<std::array<float, 4>, kMaxTiles> rects{};
    };

    // A submesh of an instance that casts its shadow into a tile, with the key it sorts by.
    struct Caster {
        std::uint64_t key = 0;
        std::uint32_t place = 0;
        std::uint32_t submesh = 0;
        std::uint32_t level = 0;
    };

    // A tile of the atlas: the projection of its light, its pixels in the atlas, and its casters sorted by pipeline.
    struct Tile {
        math::Mat4 viewProjection;
        math::Rect pixels;
        std::vector<Caster> casters;
    };

    // What an instance that the view holds covers in the space of the sun: the rectangle across the light, and the depths along the camera between which it lies.
    struct Footprint {
        float left = 0.0F;
        float right = 0.0F;
        float bottom = 0.0F;
        float top = 0.0F;
        float nearest = 0.0F;
        float farthest = 0.0F;
    };

    // The shadows of one view, whose tiles keep their lists of casters, and the footprints of what it holds, for the views of later frames.
    struct Plan {
        std::array<Tile, kMaxTiles> tiles;
        std::vector<Footprint> footprints;
        std::size_t tileCount = 0;
        std::size_t spotCount = 0;
        bool sun = false;
        Block block;
    };

    ShadowPlanner3D(const DepthConvention3D& depth, bool originTopLeft, int maxImageSize) noexcept;

    [[nodiscard]] int getAtlasWidth() const noexcept {
        return atlasWidth;
    }
    [[nodiscard]] int getAtlasHeight() const noexcept {
        return atlasHeight;
    }

    // The bits of the pipeline that a submesh casts its shadow with, and whether it casts one at all, which a blended surface and a surface of the overlay queue do not.
    [[nodiscard]] static std::uint32_t getCasterBits(const Mesh3D& mesh, const Material3D& material) noexcept;
    [[nodiscard]] static bool casts(const Material3D& material) noexcept;

    // Starts the plan of a view, which then holds no tile.
    void begin(Plan& plan, const Camera3D& camera) const noexcept;

    // Plans the cascades of a directional light, the tile of a spot light or the six tiles of a point light, and returns the first tile it takes plus 1, which the lights block of the view keeps, or 0 when the plan has no room left for it: the plan takes one directional light and `kMaxSpots` tiles of spot and point lights.
    [[nodiscard]] float addSun(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& viewProjection, const math::Mat4& inverseViewProjection, const RenderWorld3D::LightOptions& light) const;
    [[nodiscard]] float addSpot(Plan& plan, const RenderWorld3D& world, const RenderWorld3D::LightOptions& light) const;
    [[nodiscard]] float addPoint(Plan& plan, const RenderWorld3D& world, const RenderWorld3D::LightOptions& light) const;

  private:
    // The share of the cascades that follows the growth of the view by distance, against an even split, which keeps near shadows sharp.
    static constexpr float kSplitLambda = 0.75F;

    // The last share of each cascade that blends into the next one, and of the shadow distance that fades to full light.
    static constexpr float kCascadeBlend = 0.1F;
    static constexpr float kDistanceFade = 0.1F;

    // The margin of texels of the lookups inside a tile, which keeps the tent filter of a point, which reaches 2.5 texels and a bilinear texel past them, from reading a neighbor.
    static constexpr float kRectMargin = 3.5F;

    // The steps that the sides of a cascade take as they shrink to fit what the view holds, four to each halving, so a side changes only when what the view holds changes by a step.
    static constexpr float kFitSteps = 4.0F;

    // The start of a rectangle that grows to hold points, farther than any point.
    static constexpr float kFar = std::numeric_limits<float>::max();

    // The near plane of a spot or point light, as a share of its range.
    static constexpr float kSpotNear = 0.001F;

    // The faces of the cube of a point light, in the order the mesh program picks them by the axis along which a point lies farthest from the light: positive and negative x, y and z.
    static constexpr std::array<math::Vec3, 6> kCubeFaces{{{1.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}}};

    [[nodiscard]] static math::Mat4 lookFrom(math::Vec3 eye, math::Vec3 direction);
    [[nodiscard]] static math::Vec3 unproject(const math::Mat4& inverseViewProjection, float x, float y, float depth) noexcept;
    [[nodiscard]] static float fitSide(float side, float most) noexcept;
    void measureFootprints(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& viewProjection, const math::Mat4& lightView) const;
    [[nodiscard]] static std::uint64_t makeKey(std::uint32_t bits, const Mesh3D& mesh, const Material3D& material) noexcept;

    [[nodiscard]] math::Rect getCascadePixels(std::size_t cascade) const noexcept;
    [[nodiscard]] math::Rect getSpotPixels(std::size_t spot) const noexcept;
    [[nodiscard]] math::Mat4 makeLookup(const math::Mat4& viewProjection, const math::Rect& pixels) const noexcept;
    [[nodiscard]] std::array<float, 4> makeRect(const math::Rect& pixels) const noexcept;
    void finishTile(Plan& plan, std::size_t index, const math::Mat4& viewProjection, const math::Rect& pixels, const std::array<float, 4>& info) const;
    void addPerspectiveTile(Plan& plan, const RenderWorld3D& world, const RenderWorld3D::LightOptions& light, math::Vec3 direction, float fieldOfView) const;
    void collectCasters(Tile& tile, const RenderWorld3D& world, const math::Frustum& frustum) const;

    DepthConvention3D depth;
    bool originTopLeft = true;
    int atlasWidth = 4096;
    int atlasHeight = 2048;
    int cascadeSize = 1024;
    int spotSize = 512;
};

} // namespace haylen::graphics3d
