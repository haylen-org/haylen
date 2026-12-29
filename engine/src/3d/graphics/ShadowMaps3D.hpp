#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/CasterDrawer3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowCache3D.hpp"
#include "3d/graphics/ShadowImages3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/ViewCulling3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Plans the maps of the shadows of a view and draws their cascades and tiles, with the moments and the light of transparent casters.
class ShadowMaps3D final {
  public:
    // The frames in which no view casts a shadow before the images of the shadows go.
    static constexpr std::uint64_t kIdleFrames = 240;

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ShadowImages3D& shadowImages;
        ShadowPlanner3D& planner;
        ShadowCache3D& shadowCache;
        LightLayers3D& lightLayers;
        CasterDrawer3D& casterDrawer;
        const ViewCulling3D& viewCulling;
    };

    explicit ShadowMaps3D(const Parts& parts) noexcept : shared(parts.shared), shadowImages(parts.shadowImages), planner(parts.planner), shadowCache(parts.shadowCache), lightLayers(parts.lightLayers), casterDrawer(parts.casterDrawer), viewCulling(parts.viewCulling) {}

    void beginShadows();
    void forgetShadows();
    void endShadows();
    void resizeAgain();
    void planShadows(ViewState3D& view, std::size_t taken) const;
    void cacheShadows();
    void resizeShadows();
    void prepareShadows();
    void prepareShadowLayers();
    void drawShadows(ViewState3D& view);
    void drawLocalShadows();
    void prepareShadowSampler();

    [[nodiscard]] bool getPreparedShadowsWait() const noexcept {
        return preparedShadowsWait;
    }
    [[nodiscard]] bool getLocalShadowsWait() const noexcept {
        return localShadowsWait;
    }
    [[nodiscard]] bool getCascadesWait() const noexcept {
        return cascadesWait;
    }
    [[nodiscard]] std::size_t getShadowsHeld() const noexcept {
        return shadowsHeld;
    }

  private:
    // The draws that waited before a tile of the shadows drew: those that hold a view back, and all that were left out.
    struct TileWaits {
        std::size_t count = 0;
        std::size_t leftOut = 0;
    };

    // The exponent that warps the depths of the exponential variance filter, as `kHaylenMomentsExponent` of `haylen/3d/lighting3d.glsl` does.
    static constexpr float kEvsmExponent = 5.54F;

    struct ClearBlock {
        std::array<float, 4> depth{};
    };

    struct BlurBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> origin{};
    };

    // The blocks of the passes that build the pyramids of the soft shadows: the first texel of what a pass reads with the texels on a side that a texel of its image takes, or for the whole pyramid the blocks on a side of its first level, the first pixel that it draws, and for the first level the numbers that turn a depth into a distance.
    struct ShadowPyramidBlock {
        std::array<float, 4> source{};
        std::array<float, 4> origin{};
        std::array<float, 4> reach{};
    };

    // The passes that build the pyramids of the soft shadows, by the key of their pipelines among those of the tiles: the first level from the depths, a later level from an earlier one, and the whole pyramid into the layer of the moments.
    enum class ShadowPyramidPass : std::uint8_t {
        Depths = 3,
        Blocks = 4,
        Whole = 5,
    };

    // The tiles of moments of the smallest side that fit across the layers of the light.
    static constexpr int kMomentsAcrossLayers = 64;

    // The images that the moments of a tile of one side draw into before their blur reaches the atlas of the moments: the moments with the depth of their casters, and the moments blurred across.
    struct MomentsScratch {
        graphics::GpuObject<gpu::Device::Image> moments;
        graphics::GpuObject<gpu::Device::Image> depth;
        graphics::GpuObject<gpu::Device::Image> blurred;
    };

    // The slot of the block of the programs of the tiles.
    static constexpr int kTilesBlock = 0;

    void releaseImages();
    void noteShadows();
    [[nodiscard]] std::size_t countCaustics(const ShadowPlanner3D::Tile& tile, const RenderWorld3D::Instances& instances) const;
    void drawCascades(const ViewState3D& leader);
    [[nodiscard]] bool keepsTile(std::size_t index, const TileWaits& before);
    void drawLocalPyramids();
    void drawCasters(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream, bool moments);
    void drawTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream);
    void drawMomentsTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream);
    [[nodiscard]] CasterDrawer3D::CausticsBlock makeCausticsBlock(const ShadowPlanner3D::Tile& tile) const;
    void drawCascadeTransmittance(const ViewState3D& leader);
    void clearTile(const math::Rect2D& pixels);
    void drawMoments(const ShadowPlanner3D::Tile& tile, std::span<const DrawItem3D> casters, const ViewState3D& view, const RecordStream3D& stream);
    void blurMoments(gpu::Device::Image source, gpu::Device::Image destination, int layer, const math::Rect2D& pixels, const std::array<float, 4>& settings, std::array<float, 2> origin);
    [[nodiscard]] MomentsScratch& getMomentsScratch(int size);
    void drawShadowPyramids(std::span<const ShadowPlanner3D::Tile* const> tiles);

    // The pyramids of soft shadows draw through all of their pipelines or not at all, so every one starts to compile at once.
    [[nodiscard]] bool isPreparingShadowPyramids();
    void beginShadowPyramids(gpu::Device::Image image, gpu::Device::Load load, int layer = 0);
    void drawShadowPyramid(ShadowPyramidPass pass, const math::Rect2D& pixels, const ShadowPyramidBlock& block, std::span<const gpu::Device::Image> images);
    [[nodiscard]] gpu::Device::Pipeline getShadowPyramidPipeline(ShadowPyramidPass pass);

    RendererState3D& shared;
    ShadowImages3D& shadowImages;
    ShadowPlanner3D& planner;
    ShadowCache3D& shadowCache;
    LightLayers3D& lightLayers;
    CasterDrawer3D& casterDrawer;
    const ViewCulling3D& viewCulling;

    // The texels on a side that the shadow maps took last, the draws of the casters of depth and of the transparent casters of each entry of the cache that draws in the frame with the view whose stream holds their runs, the images of each side of a tile that the blur of its moments passes through, and the two images that the pyramids of the soft shadows take turns in with the tiles that build theirs.
    int shadowMapSize = 0;
    std::vector<std::vector<DrawItem3D>> localCasters;
    std::vector<std::vector<DrawItem3D>> localTransparent;
    std::vector<std::size_t> localViews;
    std::vector<std::uint8_t> localComplete;
    std::array<MomentsScratch, 5> momentsScratch;
    std::array<graphics::GpuObject<gpu::Device::Image>, 2> shadowPyramids;
    std::vector<const ShadowPlanner3D::Tile*> shadowPyramidTiles;
    bool localDrawn = false;
    bool preparedShadowsWait = false;

    // Whether casters of the tiles that every view reads, and of the cascades that `shadowsHeld` names, wait for their pipelines in this frame.
    bool localShadowsWait = false;
    bool cascadesWait = false;

    // The view, plus 1, whose shadows the atlas holds, which the views of its group read without drawing them again.
    std::size_t shadowsHeld = 0;

    // The last frame in which a view cast a shadow.
    std::uint64_t castFrame = 0;
};

} // namespace haylen::graphics3d
