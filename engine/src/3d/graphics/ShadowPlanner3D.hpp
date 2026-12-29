#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Plans the shadows of a view of the 3D renderer in one depth image, the shadow atlas: up to four cascades of one directional light in the left half of the atlas, and in its right half the tiles of spot lights and of the six faces of the cube around each point light, which `ShadowCache3D` places by how much of the screen each light covers and keeps while nothing they show changes, with the casters of each tile and the block that the lit surfaces of the view read. Opaque, masked and hashed surfaces cast into the atlas, and transparent ones, transmissive or blended, into the transmittance map over it, which keeps the share of each color of the light that they let through and the depth of the nearest of them, on a device that draws it. The atlas is four shadow maps wide and two high at the size that `resize` gives it, 4096 by 2048 texels at first, and every method but `resize` reads only the view it plans, so the views plan on the job system side by side.
class ShadowPlanner3D final {
  public:
    static constexpr std::size_t kCascades = static_cast<std::size_t>(lighting3d::Light3D::kMaxShadowCascades);
    static constexpr std::size_t kMaxLocalTiles = 128;
    static constexpr std::size_t kMaxTiles = kCascades + kMaxLocalTiles;

    // The texels along the atlas of the shadow maps that the engine starts with, which takes fewer on a device whose images are smaller.
    static constexpr int kAtlasWidth = 4096;

    // The bits of the pipeline of a caster, past those of its mesh: an alpha mask, a base color texture and colors of the vertices that its alpha reads, back faces that cast too, back faces that cast alone, a skin that bends its mesh, morph targets that move it, the moments of the variance filters, which it writes as a color, the transmittance map, which a transparent caster writes the light it lets through into, the normals and tangents of a mesh that the hooks of a surface shader read, which a caster variant without them leaves out, the extensions of a masked standard surface whose alpha comes through them, and the projection of such a surface on a mesh without texture coordinates, which reads its base color texture along the projection, the stencil of a view, which a caster flattened onto the plane of a planar shadow marks, the caustics of a transparent caster, which read the depths of its tile, the two eyes of a pass of two views, whose planar shadows mark the stencil of both eyes at once, and the positions of a skinned or morphed caster that a compute program bent, which it reads in the place of its skin and its morph targets.
    static constexpr std::uint32_t kMaskBit = 1;
    static constexpr std::uint32_t kTextureBit = 2;
    static constexpr std::uint32_t kColorBit = 4;
    static constexpr std::uint32_t kDoubleSidedBit = 8;
    static constexpr std::uint32_t kSkinBit = 1U << 12U;
    static constexpr std::uint32_t kMorphBit = 1U << 13U;
    static constexpr std::uint32_t kMomentsBit = 1U << 14U;
    static constexpr std::uint32_t kTransmittanceBit = 1U << 15U;
    static constexpr std::uint32_t kNormalBit = 1U << 16U;
    static constexpr std::uint32_t kTangentBit = 1U << 17U;
    static constexpr std::uint32_t kExtensionsBit = 1U << 18U;
    static constexpr std::uint32_t kProjectedBit = 1U << 19U;
    static constexpr std::uint32_t kBackFacesBit = 1U << 20U;
    static constexpr std::uint32_t kPlanarBit = 1U << 21U;
    static constexpr std::uint32_t kCausticsBit = 1U << 22U;
    static constexpr std::uint32_t kStereoBit = 1U << 23U;
    static constexpr std::uint32_t kDisplacedBit = 1U << 30U;
    static constexpr std::uint32_t kPreskinnedBit = 1U << 31U;

    // The places in the pipeline bits of a caster of what its mesh gives them: how it lays out its vertices, the attributes it has, one bit for each of `Mesh3D::kAttributes`, and whether its indices take 32 bits.
    static constexpr std::uint32_t kLayoutShift = 4;
    static constexpr std::uint32_t kAttributesShift = 5;
    static constexpr std::uint32_t kWideIndicesBit = 1U << 11U;
    static_assert(kAttributesShift + Mesh3D::kAttributes.size() <= 11);

    // The bit of the sort key of a draw of mirrored copies, whose triangles turn the other way around on the screen, above the steps of distance and below the id of the mesh, so the mirrored draws of a mesh and a material lie next to each other.
    static constexpr std::uint64_t kMirroredKey = 1ULL << 8U;

    // The numbers of the filters of the shadows in the first number of the filter of a tile, which the lit surfaces read.
    static constexpr float kPcfMode = 0.0F;
    static constexpr float kPcssMode = 1.0F;
    static constexpr float kVsmMode = 2.0F;
    static constexpr float kEvsmMode = 3.0F;

    // The number that the mode of the filter of a tile adds when its transparent casters fill its part of the transmittance map, which the lit surfaces then read, as `kHaylenTransmittanceMode` of `haylen/3d/lighting3d.glsl`.
    static constexpr float kTransmittanceMode = 4.0F;

    // Where a surface casts its shadow: nowhere, into the depth of the atlas, or into the transmittance map.
    enum class Cast : std::uint8_t {
        None,
        Depth,
        Transmittance,
    };

    // The block of the mesh program that holds the shadows of a view, laid out under the std140 rules as `haylen_surface_shadows` of `haylen/3d/lighting3d.glsl`: the direction the camera looks along with the count of the cascades, the far distance of each cascade, the shadow distance with the scales of its fade and of the blend between cascades, the size of a texel of the atlas with 1 when depth is reversed and the texels of the atlas along a texel of the layers of the light over it, and for each tile its lookup, the size of its texels with 1 over the range of a spot or point light and the biases of the light, the rectangle that its lookups stay inside and its filter.
    struct Block {
        std::array<float, 4> forward{};
        std::array<float, 4> splits{};
        std::array<float, 4> fade{};
        std::array<float, 4> atlasTexel{};
        std::array<std::array<float, 16>, kMaxTiles> matrices{};
        std::array<std::array<float, 4>, kMaxTiles> tiles{};
        std::array<std::array<float, 4>, kMaxTiles> rects{};
        std::array<std::array<float, 4>, kMaxTiles> filters{};

        [[nodiscard]] bool operator==(const Block&) const noexcept = default;
    };

    // The block fits the smallest uniform block that every device takes.
    static_assert(sizeof(Block) <= 16384);

    // What the block holds for one tile: its lookup, the size of its texels, 1 over the range of a spot or point light or 0 for a cascade of the sun, and the biases of its light, its rectangle and its filter. The filter holds the number of its mode, then for the percentage-closer filters the size of the source of the light and for the variance filters the share of light that they cut, and the two numbers that turn a depth of the tile into a distance from the light.
    struct Slot {
        std::array<float, 16> matrix{};
        std::array<float, 4> info{};
        std::array<float, 4> rect{};
        std::array<float, 4> filter{};
    };

    // A submesh of an instance that casts its shadow into a tile, with the key it sorts by.
    struct Caster {
        std::uint64_t key = 0;
        std::uint32_t place = 0;
        std::uint32_t submesh = 0;
        std::uint32_t level = 0;
    };

    // A tile of the atlas: the projection of its light, its pixels in the atlas, its casters of depth and its transparent casters, each sorted by pipeline, whether one of them has a surface shader of its own, whose vertex hook may move it with the time of its world or turn it to the camera, its filter with the blur of its moments, and for the moments of a spot or point light its position with 1 over its range, which the casters write the distance from, or 0 for a cascade of the sun, whose casters write their depth, and for the pyramid of the percentage-closer soft shadows the two numbers that turn a depth of the tile into a share of its farthest distance from the light, with 1 for a spot or point light and 0 for a cascade.
    struct Tile {
        math::Mat4 viewProjection;
        math::Rect2D pixels;
        std::vector<Caster> casters;
        std::vector<Caster> transparent;
        bool hooked = false;
        lighting3d::Light3D::ShadowFilter filter = lighting3d::Light3D::ShadowFilter::Pcf;
        float blur = 0.0F;
        std::array<float, 4> momentsLight{};
        std::array<float, 4> reach{};
    };

    // A tile of a spot light or of a face of a point light that a view asks the shadow cache for: the place of the light in its world and in the lights block of the view, the face of its cube, the texels it would take on a side to give each pixel of the view that it covers a texel, the place of the tile in the block of the view, and the entry of the cache that holds it.
    struct Request {
        std::uint32_t light = 0;
        std::size_t index = 0;
        std::uint32_t face = 0;
        float texels = 0.0F;
        std::size_t slot = 0;
        std::optional<std::size_t> entry;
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

    // The parts of their texels on a side that the shadows of the directional light and of the spot and point lights take in a view while the renderer lowers the quality, which a light that names its own texels leaves out.
    struct Shares {
        float sun = 1.0F;
        float local = 1.0F;
    };

    // The shadows of one view: what the quality gives the lights that leave their values to it, its cascades, which keep their lists of casters, the footprints of what it holds, its requests for tiles of spot and point lights, whether its lights filter their shadows with percentage-closer soft shadows or with moments, which pick the variants of its surfaces, and whether a light asked for the moments on a device without them.
    struct Plan {
        Quality3D::Shadows quality;
        Shares shares;
        std::array<Tile, kCascades> cascades;
        std::vector<Footprint> footprints;
        std::vector<Request> requests;
        std::size_t cascadeCount = 0;
        std::size_t localCount = 0;
        bool sun = false;

        // Whether any cascade of the directional light holds a caster.
        bool sunCasts = false;

        // Whether the directional light leaves the texels of its cascades to the quality.
        bool sunFollows = false;
        bool pcss = false;
        bool moments = false;
        std::size_t momentsRefused = 0;
        Block block;

        [[nodiscard]] bool hasTiles() const noexcept {
            return cascadeCount + localCount > 0;
        }
    };

    // The planner of the atlas of a device whose images reach `maxTextureSize` texels on a side, which draws the moments of the variance filters and the pyramids of the soft shadows only when `moments` says that it draws into images of half floats and filters them, and the transmittance map only when `transmittance` says that it draws into images of half floats and blends them.
    ShadowPlanner3D(const graphics::Device& device, const DepthConvention3D& depth, int maxTextureSize, bool moments, bool transmittance) noexcept;

    // Gives the shadow maps their texels on a side, or the most that fit the images of the device, before the views of a frame plan. The tiles planned before it lie in the atlas of the size before.
    void resize(int size) noexcept;

    [[nodiscard]] int getAtlasWidth() const noexcept {
        return mapSize * 4;
    }
    [[nodiscard]] int getAtlasHeight() const noexcept {
        return mapSize * 2;
    }

    // Whether the shadow maps take fewer texels than `resize` asked for, since the images of the device are smaller than their atlas.
    [[nodiscard]] bool isReduced() const noexcept {
        return mapSize < askedSize;
    }

    // The size of the layers of the light over the atlas, the transmittance map and the moments, which stays the same at every size of the shadow maps, and the texels of the atlas along one of their texels, the one number that the renderer and the programs of the surfaces and of the casters go from one to the other by.
    [[nodiscard]] int getLayerWidth() const noexcept {
        return layerWidth;
    }
    [[nodiscard]] int getLayerHeight() const noexcept {
        return layerWidth / 2;
    }
    [[nodiscard]] float getLayerRatio() const noexcept {
        return static_cast<float>(getAtlasWidth()) / static_cast<float>(layerWidth);
    }

    // The pixels of a tile of the atlas in the layers of the light.
    [[nodiscard]] math::Rect2D getLayerPixels(const math::Rect2D& pixels) const noexcept;

    // The square of the atlas that holds the tiles of spot and point lights, at its place in the atlas, and the sides that those tiles take: the smallest, and the largest for a light, the texels of its shadow maps for a spot light and half of them for a face of a point light.
    [[nodiscard]] math::Rect2D getLocalRegion() const noexcept;
    [[nodiscard]] int getMinTileSize() const noexcept;
    [[nodiscard]] int getMaxTileSize(const lighting3d::Light3D& light, const Quality3D::Shadows& quality) const noexcept;

    // The bits of the pipeline that a submesh casts its shadow with, or draws the depth of a target with, which takes the faces that its material draws in place of those that cast shadows, and where it casts it: a surface of the overlay queue nowhere, a transmissive or blended one into the transmittance map, or on a device without the map into the atlas when it transmits and nowhere when it blends, and every other one into the atlas.
    [[nodiscard]] static std::uint32_t getCasterBits(const Mesh3D& mesh, const Material3D& material, bool shadows, bool transmittance) noexcept;
    [[nodiscard]] Cast getCast(const Material3D& material) const noexcept;

    // Whether the device draws the transmittance map.
    [[nodiscard]] bool drawsTransmittance() const noexcept {
        return transmittanceDrawn;
    }

    // The filter that the shadows take on the device: the one asked for, or the percentage-closer filter for a softer one on a device without the moments.
    [[nodiscard]] lighting3d::Light3D::ShadowFilter getFilter(lighting3d::Light3D::ShadowFilter asked) const noexcept;

    // Starts the plan of a view, which then holds no tile, with what the quality gives the lights that leave their values to it and the parts of their texels that they take.
    void begin(Plan& plan, const Camera3D& camera, const Quality3D::Shadows& quality, const Shares& shares) const noexcept;

    // Plans the cascades of a directional light for a camera with its projection and its view matrix, and returns its first tile plus 1, which the lights block of the view keeps, or 0 when the plan holds a directional light already, the view lies past its shadows or nothing casts one into it. The projection takes no jitter, whose steps would change the size of the texels in every frame.
    [[nodiscard]] float addSun(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& projection, const math::Mat4& viewMatrix, const lighting3d::Light3D& light) const;

    // Asks for the tile of a spot light, or the six tiles of a point light, at its place in the lights of the world and in the lights block of the view, each wanting a texel for each pixel of the view that the reach of the light covers, which the projection of the whole image, the up direction of the camera and the height of the whole image in pixels measure. Returns the place of its first tile in the block plus 1, or 0 when the plan has no room left for it, past `kMaxLocalTiles` tiles.
    [[nodiscard]] float addSpot(Plan& plan, std::uint32_t place, std::size_t index, const lighting3d::Light3D& light, const math::Mat4& viewProjection, math::Vec3 up, float height) const;
    [[nodiscard]] float addPoint(Plan& plan, std::uint32_t place, std::size_t index, const lighting3d::Light3D& light, const math::Mat4& viewProjection, math::Vec3 up, float height) const;

    // Prepares the tile of a spot light, or of a face of a point light, at its pixels: its projection, its casters and what the block holds for it. Returns the digest of what it shows, which changes whenever the light or one of its casters changes what the tile holds.
    [[nodiscard]] std::uint64_t prepareLocal(Tile& tile, Slot& slot, const RenderWorld3D& world, const lighting3d::Light3D& light, const Quality3D::Shadows& quality, std::uint32_t face, const math::Rect2D& pixels) const;

    // Puts what the block holds for a tile at its place.
    static void setSlot(Block& block, std::size_t index, const Slot& slot) noexcept;

    // Whether the instance at the place casts a shadow: a visible instance that casts shadows, and for a batched instance one with copies.
    [[nodiscard]] static bool isCasting(const RenderWorld3D::Instances& instances, std::size_t place) noexcept;

    // Whether a block of the batch at the place may cast into the frustum.
    [[nodiscard]] static bool reachesBlock(const RenderWorld3D::Instances& instances, std::size_t place, const CopyBlocks3D::Block& block, const math::Frustum3D& frustum) noexcept;

  private:
    // The least share of a cascade that blends into the next one, and of the shadow distance that fades to full light, which stand for a share of 0 in the scales of the block.
    static constexpr float kLeastShare = 1e-4F;

    // The shares of light below which the variance filter and the exponential one cut the light that leaks around stacked casters, at a leak reduction of 1.
    static constexpr float kVarianceLeak = 0.25F;
    static constexpr float kExponentialLeak = 0.05F;

    // The margin of texels of the lookups inside a tile, which keeps the tent filter of a point, which reaches 2.5 texels and a bilinear texel past them, from reading a neighbor.
    static constexpr float kRectMargin = 3.5F;

    // The steps that the sides of a cascade take as they shrink to fit what the view holds, four to each halving, so a side changes only when what the view holds changes by a step.
    static constexpr float kFitSteps = 4.0F;

    // The start of a rectangle that grows to hold points, farther than any point.
    static constexpr float kFar = std::numeric_limits<float>::max();

    // The share of a shadow map that the side of the smallest tile of a spot or point light takes, and the fewest texels of that side, which leave room inside the margin of its lookups.
    static constexpr int kTilesAcrossMap = 16;
    static constexpr int kLeastTileSize = 32;

    // The near plane of a spot or point light, as a share of its range.
    static constexpr float kSpotNear = 0.001F;

    // The faces of the cube of a point light, in the order the mesh program picks them by the axis along which a point lies farthest from the light: positive and negative x, y and z.
    static constexpr std::array<math::Vec3, 6> kCubeFaces{{{1.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}}};

    [[nodiscard]] static math::Mat4 lookFrom(math::Vec3 eye, math::Vec3 direction);
    [[nodiscard]] static math::Vec3 unproject(const math::Mat4& inverseProjection, float x, float y, float depth) noexcept;
    [[nodiscard]] static float fitSide(float side, float most) noexcept;

    // The start of a side of a cascade on the grid of its texels, which runs along an axis of the light from the zero of the world.
    [[nodiscard]] static float snapSide(float side, float texel, const math::DVec3& origin, math::Vec4 axis) noexcept;
    [[nodiscard]] static float measureTexels(const math::Sphere3D& reach, const math::Mat4& viewProjection, math::Vec3 up, float height) noexcept;
    [[nodiscard]] static math::Sphere3D getSpotReach(const lighting3d::Light3D& light) noexcept;
    void measureFootprints(Plan& plan, const RenderWorld3D& world, const Camera3D& camera, const math::Mat4& viewProjection, const math::Mat4& lightView) const;
    [[nodiscard]] static std::uint64_t makeKey(std::uint32_t bits, const Mesh3D& mesh, const Material3D& material) noexcept;
    [[nodiscard]] static std::uint64_t mix(std::uint64_t value) noexcept;
    [[nodiscard]] std::uint64_t digestCaster(const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t submesh, std::uint32_t level, std::uint64_t key, bool transparent) const noexcept;
    [[nodiscard]] std::uint64_t digestTextures(std::uint64_t digest, const Material3D& material, bool transparent) const noexcept;
    static void sortCasters(std::vector<Caster>& casters);
    static void markTransmittance(const Tile& tile, Slot& slot) noexcept;

    [[nodiscard]] math::Rect2D getCascadePixels(std::size_t cascade, int size) const noexcept;
    [[nodiscard]] math::Mat4 makeLookup(const math::Mat4& viewProjection, const math::Rect2D& pixels) const noexcept;
    [[nodiscard]] std::array<float, 4> makeRect(const math::Rect2D& pixels) const noexcept;
    [[nodiscard]] std::array<float, 4> makeFilter(const lighting3d::Light3D& light, lighting3d::Light3D::ShadowFilter filter, const math::Mat4& projection, bool perspective) const noexcept;
    void fillTile(Tile& tile, Slot& slot, const lighting3d::Light3D& light, lighting3d::Light3D::ShadowFilter filter, const math::Mat4& projection, const math::Mat4& lightView, const math::Rect2D& pixels, const std::array<float, 4>& info, bool perspective) const;
    void addRequest(Plan& plan, std::uint32_t place, std::size_t index, const lighting3d::Light3D& light, std::uint32_t face, float texels) const;
    [[nodiscard]] std::uint64_t collectCasters(Tile& tile, const RenderWorld3D& world, const math::Frustum3D& frustum) const;
    [[nodiscard]] std::uint64_t addCasters(Tile& tile, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::uint64_t shapes) const;

    const graphics::Device& device;
    DepthConvention3D depth;
    bool momentsDrawn = false;
    bool transmittanceDrawn = false;
    int maxTextureSize = 0;
    int askedSize = kAtlasWidth / 4;
    int mapSize = kAtlasWidth / 4;
    int layerWidth = kAtlasWidth / 2;
};

} // namespace haylen::graphics3d
