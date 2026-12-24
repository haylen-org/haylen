#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/MaskDrawer3D.hpp"
#include "3d/graphics/RendererExtensions3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Runs the effects of a view in their order: those of the screen, the antialiasing, the exposure, those of the lens and those of the display.
class PostChain3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const LightLayers3D& lightLayers;
        const RendererExtensions3D& extensions;
        ViewOutput3D& viewOutput;
        ViewImages3D& viewImages;
        MaskDrawer3D& maskDrawer;
    };

    explicit PostChain3D(const Parts& parts) noexcept : shared(parts.shared), lightLayers(parts.lightLayers), extensions(parts.extensions), viewOutput(parts.viewOutput), viewImages(parts.viewImages), maskDrawer(parts.maskDrawer) {}

    void loadExposure();
    static void releaseSteps(ViewState3D& view);
    void checkEffects(const Camera3D& camera) const;
    void findEffects(ViewState3D& view);
    [[nodiscard]] ViewEffect3D::Support measureEffect(const ViewEffect3D& effect) const;
    [[nodiscard]] PostEffect3D::Support measurePostEffect(const PostEffect3D& effect) const;
    [[nodiscard]] Antialiasing3D::Support measureAntialiasing(const Antialiasing3D& antialiasing) const;
    void checkAntialiasing(const Camera3D& camera) const;
    [[nodiscard]] bool gathersSamples(const Camera3D& camera) const;
    void findAntialiasing(ViewState3D& view, const Camera3D& camera);
    void prepareAntialiasing(ViewState3D& view);
    void antialias(ViewState3D& view);
    void rescale(ViewState3D& view);
    void checkPostEffects(const Camera3D& camera) const;
    void findPostEffects(ViewState3D& view, const RenderWorld3D::View& shown);
    void preparePostEffects(ViewState3D& view);
    void runPostEffects(ViewState3D& view, PostEffect3D::Stage stage);
    void drawDisplay(ViewState3D& view);
    void keepColors(const ViewState3D& view);
    void checkToneMapping(const Camera3D& camera) const;
    void drawEyeLight(ViewState3D& view);
    void runEffects(ViewState3D& view);
    void keepLight(const ViewState3D& view);
    void adaptExposure(ViewState3D& view, bool waits);
    [[nodiscard]] bool canAdapt(const Camera3D& camera) const;

  private:
    struct Scaling {
        std::array<ViewImages3D::ScaleFilter, 2> filters{};
        std::size_t count = 0;
    };

    // The blocks of the passes of the automatic exposure, whose numbers `exposure3d.glsl` describes.
    struct LuminanceBlock {
        std::array<float, 4> settings{};
    };

    struct AdaptBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> target{};
    };

    // The sides of the images of the luminance of a view, each 4 times smaller than the one before.
    static constexpr std::array<int, 4> kLuminanceSides{64, 16, 4, 1};

    void noteSupport(Degradation3D::Kind kind, std::string_view subject, std::string_view name, bool runs, std::string_view reason);
    [[nodiscard]] gpu::Device::Image getAutoExposure(const ViewState3D& view) const;
    [[nodiscard]] static Scaling planScaling(const ViewState3D& view);
    [[nodiscard]] static std::size_t countEarlier(const ViewState3D& view, std::size_t index);
    void takePostEffect(ViewState3D& view, const Camera3D::PostEffect& effect, const std::shared_ptr<PostEffect3D>& value);
    bool keepStepImages(const ViewState3D& view, ViewState3D::StepImages& images, const ViewState3D::StepImages::Shape& asked, std::string_view label, std::string_view addedLabel = {});
    static void join(ViewEffect3D::Outputs& outputs, const ViewEffect3D::Outputs& added) noexcept;
    void drawExposurePass(const graphics::RenderTarget& target, std::string_view program, bool layers, const gpu::Device::Bindings& bindings, std::span<const std::byte> block);
    [[nodiscard]] gpu::Device::Pipeline getExposurePipeline(std::string_view program, bool layers);

    RendererState3D& shared;
    const LightLayers3D& lightLayers;
    const RendererExtensions3D& extensions;
    ViewOutput3D& viewOutput;
    ViewImages3D& viewImages;
    MaskDrawer3D& maskDrawer;
    std::optional<graphics::Shader> exposureShader;
    std::optional<graphics::Shader> historyShader;

    // The shader that `drawEyeLight` draws through.
    std::optional<graphics::Shader> eyeLightShader;
};

} // namespace haylen::graphics3d
