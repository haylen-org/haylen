#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/CloudLayers3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The clouds with a body, which the package `cloudvolumes3d` draws. A view walks along the ray of each pixel of an image of half its size through the layer, up to the surface that its G-buffer holds there, and lays that image over its opaque surfaces and its sky. The clouds stand where the flat form of their layer covers its tile, with the same optical depth, so the bakes, the shadow and the far sky, which all read the flat form, agree with them. Two volumes of noise that repeat give them their shape, which draw once and exist only while a view shows such clouds.
class CloudVolumes3D final {
  public:
    // The images that a view marches into, which it keeps while its size and its count of eyes stay.
    struct Images {
        graphics::GpuObject<gpu::Device::Image> clouds{};
        graphics::GpuObject<gpu::Device::Image> meters{};
        int width = 0;
        int height = 0;
        int views = 0;
    };

    // An eye of a view: the matrix that takes a point of its image in clip space on the near plane to the point of the world of a camera at the origin, the direction that it looks along, the size of a pixel of the view at one meter, and the numbers that read its depth.
    struct Eye {
        math::Mat4 toWorld{};
        math::Vec3 forward{};
        float pixel = 0.0F;
        ViewEffect3D::Reconstruction reconstruction{};
    };

    // What the clouds read of a view: its eyes, its size, the scale and the offset that take a pixel to clip space, its depth with the value of the farthest depth, and the sky with the layers of clouds as its eye sees them and the height of its horizon.
    struct Frame {
        std::span<const Eye> eyes{};
        int width = 1;
        int height = 1;
        std::array<float, 4> place{};
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        const lighting3d::Environment3D::Options& options;
        const CloudLayers3D& layers;
        const CloudLayers3D::Block& block;
        const AirTables3D::Sky& sky;
        float horizon = 0.0F;
    };

    // How a view takes the light of the clouds: its format, the format of its depth, its count of samples, the factor of the light, whether it keeps its light compressed, and whether its format holds no light below 0.
    struct Target {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
        int samples = 1;
        float light = 1.0F;
        bool compresses = false;
        bool unsignedLight = false;
    };

    CloudVolumes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages);

    // The visible layer of an environment whose clouds have a body, or `nullptr`.
    [[nodiscard]] static const lighting3d::Environment3D::CloudLayer* findVolume(const lighting3d::Environment3D::Options& options) noexcept;

    // Asks for the volumes of noise in a frame whose views show the clouds, which `draw` makes before the views draw.
    void request(std::uint64_t frame) noexcept;
    void draw();

    // Marches through the clouds of a view into its images, in a pass of its own.
    void march(Images& images, const Frame& frame);

    // Lays the clouds over the view in the pass that draws it.
    void lay(const Images& images, const Frame& frame, const Target& target);

    // Lets go of the volumes that no frame asked for in the last `CloudLayers3D::kKeptFrames` frames.
    void endFrame(std::uint64_t frame) noexcept;

    // Draws the volumes again on the GPU device that replaced a lost one.
    void refill() noexcept;

  private:
    // The programs in the order of `kPrograms`.
    enum class Program : std::uint8_t {
        Billows,
        Wisps,
        March,
        Lay,
    };

    // The rows that both programs of a view start with, laid out under the std140 rules, for two eyes, whose second one repeats the first in a view of one.
    struct EyesBlock {
        std::array<std::array<float, 16>, 2> toWorld{};
        std::array<std::array<float, 4>, 2> forward{};
        std::array<std::array<float, 4>, 2> size{};
        std::array<std::array<float, 4>, 2> offsets{};
        std::array<std::array<float, 4>, 2> depth{};
    };

    struct MarchBlock {
        EyesBlock eyes{};
        std::array<float, 4> place{};
        std::array<float, 4> pixels{};
        std::array<float, 4> volume{};
        std::array<float, 4> steps{};
    };

    struct LayBlock {
        EyesBlock eyes{};
        std::array<float, 4> place{};
        std::array<float, 4> texels{};
        std::array<float, 4> settings{};
    };

    static constexpr std::array<std::string_view, 4> kPrograms{"cloudvolumes3d_billows", "cloudvolumes3d_wisps", "cloudvolumes3d_march", "cloudvolumes3d_lay"};
    static constexpr std::string_view kStereo = "stereo";
    static constexpr gpu::Device::PixelFormat kNoiseFormat = gpu::Device::PixelFormat::R8;
    static constexpr gpu::Device::PixelFormat kCloudsFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr gpu::Device::PixelFormat kMetersFormat = gpu::Device::PixelFormat::Rg16Float;

    // The sides of the volumes of noise in texels with their mip levels.
    static constexpr int kBillowsSide = 128;
    static constexpr int kBillowsLevels = 8;
    static constexpr int kWispsSide = 32;
    static constexpr int kWispsLevels = 6;

    // The pixels of the view along a texel of the march, and the most steps along a ray and from a step toward a light.
    static constexpr int kPixels = 2;
    static constexpr float kSteps = 64.0F;
    static constexpr float kLightSteps = 6.0F;

    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr std::size_t kNoiseTextures = 5;

    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeNoise(int side, int levels, std::string_view label);
    void drawNoise(gpu::Device::Image image, int side, Program program);
    void prepareImages(Images& images, const Frame& frame);
    [[nodiscard]] static EyesBlock makeEyes(const Frame& frame) noexcept;
    [[nodiscard]] gpu::Device::Pipeline getNoisePipeline(Program program);
    [[nodiscard]] gpu::Device::Pipeline getMarchPipeline(int views);
    [[nodiscard]] gpu::Device::Pipeline getLayPipeline(const Target& target, int views);
    [[nodiscard]] const graphics::Shader& getShader();
    void beginDraw(gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    const graphics::Shader* shader = nullptr;
    graphics::GpuObject<gpu::Device::Image> billows{};
    graphics::GpuObject<gpu::Device::Image> wisps{};
    bool noiseWaits = false;
    std::uint64_t usedFrame = 0;
};

} // namespace haylen::graphics3d
