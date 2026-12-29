#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Gives every view its slot and its images, resolves and scales its light, and decides which pairs of eyes draw in one pass.
class ViewImages3D final {
  public:
    // The block of the filter of the light of a view to the size of its area, whose rows `scale3d.glsl` describes.
    struct ScaleBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> size{};
    };

    // The filters of the scale of a view and their programs in the shader package `scale3d`, in the order of the values, and the filters that a view runs in turn.
    enum class ScaleFilter : std::uint8_t {
        Average,
        Nearest,
        Edges,
        Sharpen,
    };

    static constexpr gpu::Device::PixelFormat kRevealageFormat = DeviceSupport3D::kRevealageFormat;

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

    ViewImages3D(RendererState3D& state, const SurfaceVariants3D& programs) noexcept : shared(state), variants(programs) {}

    void loadResolve();
    void forgetPairs();

    // Moves the slot of the next view of the frame to its place: the one that the same view drew through before, the first of them for views that show the same, or one that no view took lately.
    ViewState3D& takeSlot(const std::shared_ptr<RenderWorld3D>& world, const ViewSight3D& sight);
    [[nodiscard]] static float findScale(const Camera3D& camera, int height) noexcept;
    [[nodiscard]] static int scaleSide(int side, float scale) noexcept;
    void chooseSceneDepths();
    void prepareTarget(ViewState3D& view);
    void prepareUntoned(ViewState3D& view, bool weighted);
    void measureSurfaces(ViewState3D& view);
    void prepareShadingRates(ViewState3D& view);
    void measureShadingRates(ViewState3D& view);
    void prepareFrameData(ViewState3D& view);
    [[nodiscard]] gpu::Device::Image drawScale(const ViewState3D& view, ScaleFilter filter, gpu::Device::Image source, gpu::Device::Image target, const ScaleBlock& block, std::string_view label);
    void placeDepth(ViewState3D& view) const;
    void prepareScaleShader();
    void pairEyes(std::size_t first, std::size_t second);
    [[nodiscard]] bool canMergeEyes(const ViewState3D& first, const ViewState3D& second);
    void prepareStereoImages(ViewState3D& view);
    static void writeStereoBlock(ViewState3D& view, const ViewState3D& second);
    void applyViewBlock(const ViewState3D& view);
    [[nodiscard]] gpu::Device::PixelFormat chooseFormat(const Camera3D& camera) const;
    void resolveView(const ViewState3D& view, const graphics::RenderTarget& target, std::size_t index);
    [[nodiscard]] gpu::Device::Image getAdded(const ViewState3D& view);

    [[nodiscard]] std::optional<graphics::Shader>& getScaleShader() noexcept {
        return scaleShader;
    }
    [[nodiscard]] const std::vector<std::pair<std::size_t, std::size_t>>& getEyePairs() const noexcept {
        return eyePairs;
    }

  private:
    // Whether the contents of a shader draw the surfaces of a pass of two views, which a shader does when its variants take `stereo` and none of them writes the depth of the points that its hook moves, since that depth follows the matrix of one eye.
    struct StereoShader {
        std::weak_ptr<graphics::ShaderResource> resource;
        std::uint32_t version = 0;
        bool draws = false;
    };

    // The settings of the fragment stage of the resolve program, with the count of samples in their first number.
    struct ResolveBlock {
        std::array<float, 4> settings{};
    };

    static constexpr std::array<std::string_view, 4> kScalePrograms{"scale3d", "scale3d_nearest", "scale3d_edges", "scale3d_sharpen"};

    [[nodiscard]] ViewState3D::Identity identify(const std::shared_ptr<RenderWorld3D>& world, const ViewSight3D& sight) const;
    [[nodiscard]] std::size_t findFreeSlot() const noexcept;
    [[nodiscard]] bool drawsStereo(const graphics::Shader& shader);
    [[nodiscard]] gpu::Device::Pipeline getResolvePipeline(gpu::Device::PixelFormat format);

    RendererState3D& shared;
    const SurfaceVariants3D& variants;
    std::optional<graphics::Shader> resolveShader;
    std::optional<graphics::ComputeProgram> shadingRateProgram;
    std::optional<graphics::Shader> scaleShader;

    // The pairs of eyes of the frame, the first eye before the second, and the shaders of surfaces that the views of two eyes met, whether each draws them.
    std::vector<std::pair<std::size_t, std::size_t>> eyePairs;
    std::vector<StereoShader> stereoShaders;
};

} // namespace haylen::graphics3d
