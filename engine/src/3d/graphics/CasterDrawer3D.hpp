#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/CopyCulling3D.hpp"
#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowImages3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/StereoViewBlock3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewBlock3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Draws the depth of surfaces from any eye, for the maps of the shadows, the depth of a render target and the pyramid of the occluders.
class CasterDrawer3D final {
  public:
    // The format of the transmittance map of the shadows, which a device draws into and blends for it, as half floats that keep the depth of the nearest transparent caster in their alpha.
    static constexpr gpu::Device::PixelFormat kTransmittanceFormat = DeviceSupport3D::kTransmittanceFormat;

    // The format of the moments of the variance filters, which a device draws into and filters for them, and the blocks of the passes that keep the tiles of the atlas: the depth that a clear writes, the light of the moments that a caster writes, and the step, the radius and the first pixel of a blur.
    static constexpr gpu::Device::PixelFormat kMomentsFormat = DeviceSupport3D::kMomentsFormat;

    struct MomentsBlock {
        std::array<float, 4> light{};
        std::array<float, 4> settings{};
    };

    struct CausticsBlock {
        std::array<float, 16> clip{};
        std::array<float, 16> world{};
        std::array<float, 4> depths{};
        std::array<float, 4> light{};
        std::array<float, 4> source{};
    };

    // The state of a pass that draws casters into a depth image, a tile of the atlas, the image of the moments of a tile or the depth of a render target: the format and the samples of its depth, the label of its pipelines, the view whose block the casters draw through with the matrix of the pass, so a surface shader that moves its vertices, or turns them to the camera, draws the depth of what the view sees, the stream that holds the records of their runs, the instances of the world of the view, what the pass applied last, and for the moments of a variance filter the block of their light, which the casters then write as a color.
    struct CasterPass {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Depth32Float;
        int samples = 1;
        std::string_view label;
        const ViewState3D* view = nullptr;
        const RecordStream3D* stream = nullptr;
        ViewBlock3D viewBlock;
        std::optional<StereoViewBlock3D> stereoBlock{};
        RenderWorld3D::Instances instances;
        std::optional<MomentsBlock> moments{};
        std::optional<CausticsBlock> caustics{};
        gpu::Device::Image causticsMoments{};
        float alphaNoise = -1.0F;
        bool shadows = false;
        bool transmittance = false;
        bool planar = false;

        // The position of the light with 1, or the direction that it shines along with 0, in a pass that flattens the world onto a plane, whose matrix has no inverse. The matrix of every other pass gives its eye.
        std::optional<std::array<float, 4>> ray{};
        AppliedState3D applied{};
    };

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ShadowImages3D& shadowImages;
        const ShadowPlanner3D& planner;
        const SurfaceVariants3D& variants;
        DrawBinder3D& binder;
        SurfacePipelines3D& pipelines;
        const CopyCulling3D& copyCulling;
    };

    explicit CasterDrawer3D(const Parts& parts) noexcept : shared(parts.shared), shadowImages(parts.shadowImages), planner(parts.planner), variants(parts.variants), binder(parts.binder), pipelines(parts.pipelines), copyCulling(parts.copyCulling) {}

    void loadTiles();
    void loadPreskinning();
    void drawPyramid(ViewState3D& view);
    void preskinCasters();
    void drawCaster(CasterPass& pass, const DrawItem3D& caster);
    void prepareCasters(const ViewState3D& view);
    [[nodiscard]] gpu::Device::Pipeline getTilesPipeline(bool blur);
    [[nodiscard]] gpu::Device::Pipeline getWhitePipeline();

    [[nodiscard]] const std::optional<graphics::ComputeProgram>& getPreskinProgram() const noexcept {
        return preskinProgram;
    }
    [[nodiscard]] std::optional<graphics::Shader>& getTilesShader() noexcept {
        return tilesShader;
    }

  private:
    // The slots of the blocks of the program of the casters. The moments of the variance filters and the caustics of the transmittance map never meet in one caster, so they share a slot.
    static constexpr int kCasterMomentsBlock = 3;
    static constexpr int kCasterCausticsBlock = 3;
    static constexpr std::string_view kPreskinProgram = "preskin3d";

    [[nodiscard]] bool waitsForCaster(gpu::Device::Pipeline pipeline, std::uint32_t casterBits);
    [[nodiscard]] std::uint32_t getCasterBits(const CasterPass& pass, const Mesh3D& mesh, const Material3D& material, bool clips) const noexcept;
    void prepareCaster(const CasterPass& pass, const DrawItem3D& caster);
    [[nodiscard]] static bool takesPreskinned(std::uint32_t casterBits) noexcept;
    [[nodiscard]] static MeshState3D::AlphaDraw getCasterAlphaDraw(const Material3D::Options& options, bool transmittance) noexcept;

    RendererState3D& shared;
    ShadowImages3D& shadowImages;
    const ShadowPlanner3D& planner;
    const SurfaceVariants3D& variants;
    DrawBinder3D& binder;
    SurfacePipelines3D& pipelines;
    const CopyCulling3D& copyCulling;

    // The compute program that bends the skinned and morphed casters of the shadow maps once for every pose, on a device that `MeshDeformation3D::preskins` names while the app keeps the package `preskin3d`.
    std::optional<graphics::ComputeProgram> preskinProgram;

    // Whether the casters of the view that draws are bent, which they are not while the program compiles.
    bool preskinned = false;
    bool bendsCasters = false;
    std::optional<graphics::Shader> tilesShader;
};

} // namespace haylen::graphics3d
