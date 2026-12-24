#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/CloudLayers3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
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

// The clouds with a body, which the package `cloudvolumes3d` draws. A view walks along the ray of each texel of an image, which the quality makes smaller than the view, through the layer, up to the surface that its G-buffer holds there, and lays that image over its opaque surfaces and its sky. One texel in each square of four marches in a frame and the others come from the frame before, moved by the camera and the wind, while a view without a frame before marches through all of them. The clouds stand where the flat form of their layer covers its tile, with the same optical depth, so the bakes, the shadow and the far sky, which all read the flat form, agree with them. Two volumes of noise that repeat give them their shape, which draw once and exist only while a view shows such clouds.
class CloudVolumes3D final {
  public:
    using Layer = CloudLayers3D::Layer;

    // How finely a view marches: the pixels of the view along a texel of the clouds, and the most steps along a ray and from a step toward a light.
    struct Detail {
        int pixels = 2;
        int steps = 64;
        int lightSteps = 6;

        friend bool operator==(const Detail&, const Detail&) = default;
    };

    // An image of the clouds with their light and the share of the light behind that they hide, and one of the meters to them and to the surface behind them.
    struct Picture {
        graphics::GpuObject<gpu::Device::Image> clouds{};
        graphics::GpuObject<gpu::Device::Image> meters{};
    };

    // The images of a view, which it keeps while its size and its count of eyes stay: the texels that marched in the frame, and the clouds of the frame and of the one before. Then the layer, the block and the sight that the view drew last, the frames that it marched, and those that it held still for.
    struct Images {
        Picture marched{};
        std::array<Picture, 2> gathered{};
        std::size_t current = 0;
        int width = 0;
        int height = 0;
        int views = 0;
        Detail detail{};
        Layer layer{};
        CloudLayers3D::Block block{};
        SkySight3D sight{};
        std::uint64_t frames = 0;
        std::uint64_t stillFrames = 0;
        bool drawn = false;
    };

    // An eye of a view: its position, the matrix that takes a point of its image in clip space on the near plane to the point of the world of a camera at the origin, the one that takes a direction of the world to clip space in the frame before, both without jitter, the direction that it looks along, the size of a pixel of the view at one meter, how the depth of clip space grows along a direction of the world with its start in the fourth number, and the numbers that read its depth.
    struct Eye {
        math::Vec3 position{};
        math::Mat4 toWorld{};
        math::Mat4 toPrevious{};
        math::Vec3 forward{};
        float pixel = 0.0F;
        std::array<float, 4> slope{};
        ViewEffect3D::Reconstruction reconstruction{};
    };

    // What the clouds read of a view: its eyes, its size, the place of its top-left corner in the whole image that it draws a part of, the scale and the offset that take a pixel to clip space, its depth with the value of the farthest depth, its motion, or no image where nothing reads it, whether the view drew the frame before from the same place in the images, whether it holds still since, whether the wind moves its clouds, how finely it marches, and the sky with the layers of clouds as its eye sees them and the height of its horizon.
    struct Frame {
        std::span<const Eye> eyes{};
        int width = 1;
        int height = 1;
        std::array<int, 2> corner{};
        std::array<float, 4> place{};
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        gpu::Device::Image motion{};
        bool continues = false;
        bool still = false;
        bool drifts = false;
        Detail detail{};
        const lighting3d::Environment3D::Options& options;
        const SkySight3D& sight;
        const CloudLayers3D& layers;
        const AirTables3D::Sky& sky;
        float horizon = 0.0F;
    };

    // The fog that covers the background of a view: the block of its lights, which holds the numbers of the fog, and the cells of the grid that gathers it.
    struct Fog {
        gpu::Device::Buffer lights{};
        gpu::Device::Buffer cells{};
    };

    // How a view takes the light of the clouds: its format, the format of its depth, its count of samples, the factor of the light, whether it keeps its light compressed, whether its format holds no light below 0, whether its pass also draws the light that the blended surfaces add, which the clouds dim, and the fog in front of the clouds, or none.
    struct Target {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
        int samples = 1;
        float light = 1.0F;
        bool compresses = false;
        bool unsignedLight = false;
        bool adds = false;
        std::optional<Fog> fog{};
    };

    // Whether a view gathers more of its clouds in the next frames, once it holds still, which clouds that drift never end, and the passes that it drew, each with one draw.
    struct Result {
        bool settling = false;
        std::uint32_t passes = 0;
    };

    CloudVolumes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages);

    // The place of the visible layer of an environment whose clouds have a body among its layers, or the count of the layers for none.
    [[nodiscard]] static std::size_t findVolume(const lighting3d::Environment3D::Options& options) noexcept;

    // Asks for the volumes of noise in a frame whose views show the clouds, which `draw` makes before the views draw.
    void request(std::uint64_t frame) noexcept;
    void draw();

    // Marches through the clouds of a view into its images, in passes of its own, and writes their motion over the pixels that they hide.
    [[nodiscard]] Result march(Images& images, const Frame& frame);

    // Lays the clouds over the view in the pass that draws it, and over them the flat layer that lies between them and the eye.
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
        Gather,
        Motion,
        Lay,
        Veil,
    };

    // The rows that the programs of a view start with, laid out under the std140 rules, for two eyes, whose second one repeats the first in a view of one.
    struct EyesBlock {
        std::array<std::array<float, 16>, 2> toWorld{};
        std::array<std::array<float, 4>, 2> forward{};
        std::array<std::array<float, 4>, 2> size{};
        std::array<std::array<float, 4>, 2> slope{};
        std::array<std::array<float, 4>, 2> depth{};
    };

    struct MarchBlock {
        EyesBlock eyes{};
        std::array<float, 4> place{};
        std::array<float, 4> texel{};
        std::array<float, 4> depth{};
        std::array<float, 4> volume{};
        std::array<float, 4> steps{};
    };

    struct GatherBlock {
        EyesBlock eyes{};
        std::array<std::array<float, 16>, 2> toPrevious{};
        std::array<float, 4> place{};
        std::array<float, 4> passed{};
        std::array<float, 4> settings{};
        std::array<float, 4> sizes{};
    };

    struct MotionBlock {
        EyesBlock eyes{};
        std::array<std::array<float, 16>, 2> toPrevious{};
        std::array<float, 4> place{};
        std::array<float, 4> passed{};
        std::array<float, 4> size{};
    };

    struct LayBlock {
        EyesBlock eyes{};
        std::array<float, 4> place{};
        std::array<float, 4> size{};
        std::array<float, 4> settings{};
        std::array<std::array<float, 4>, 2> positions{};
        std::array<float, 4> facing{};
    };

    struct VeilBlock {
        std::array<std::array<float, 16>, 2> toWorld{};
        std::array<float, 4> place{};
        std::array<float, 4> settings{};
        std::array<float, 4> sky{};
        std::array<std::array<float, 4>, 2> positions{};
        std::array<float, 4> facing{};
    };

    // The first of the texels that march in a frame with the texels from one to the next.
    struct Pattern {
        float stride = 1.0F;
        float x = 0.0F;
        float y = 0.0F;
        float dither = 0.0F;
    };

    static constexpr std::array<std::string_view, 7> kPrograms{"cloudvolumes3d_billows", "cloudvolumes3d_wisps", "cloudvolumes3d_march", "cloudvolumes3d_gather", "cloudvolumes3d_motion", "cloudvolumes3d_lay", "cloudvolumes3d_veil"};
    static constexpr std::string_view kStereo = "stereo";
    static constexpr std::string_view kAdditive = "additive";
    static constexpr std::string_view kFog = "fog";
    static constexpr gpu::Device::PixelFormat kNoiseFormat = gpu::Device::PixelFormat::R8;
    static constexpr gpu::Device::PixelFormat kCloudsFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr gpu::Device::PixelFormat kMetersFormat = gpu::Device::PixelFormat::Rg16Float;

    // The sides of the volumes of noise in texels with their mip levels.
    static constexpr int kBillowsSide = 128;
    static constexpr int kBillowsLevels = 8;
    static constexpr int kWispsSide = 32;
    static constexpr int kWispsLevels = 6;

    // The texels of a square, which march in this order so the ones that follow each other lie across it.
    static constexpr std::array<std::array<float, 2>, 4> kSquare{{{0.0F, 0.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}}};

    // The frames that a view which holds still gathers, in which each texel marches eight times, and the share that a texel takes of its new march in a view that moves.
    static constexpr std::uint64_t kGathered = 32;
    static constexpr float kFresh = 0.5F;

    // The widths of a cloud that the clouds pass by the eye in a frame at most before the frame before tells nothing about them.
    static constexpr double kFarthestPass = 0.5;

    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr int kLightsBlock = 3;
    static constexpr std::size_t kFogStorage = 5;
    static constexpr std::size_t kNoiseTextures = 5;

    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeNoise(int side, int levels, std::string_view label);
    void drawNoise(gpu::Device::Image image, int side, Program program);

    // Returns whether the images of the view hold the clouds of the frame before.
    bool prepareImages(Images& images, const Frame& frame);
    [[nodiscard]] Picture makePicture(int width, int height, int views, std::string_view label);
    [[nodiscard]] static bool hasJumped(const Images& images, const Layer& layer, const SkySight3D& sight, std::size_t place) noexcept;
    void drawMarch(const Picture& picture, int width, int height, const Images& images, const Frame& frame, const Pattern& pattern);
    void drawGather(const Images& images, const Frame& frame, const Pattern& pattern, const std::array<float, 4>& passed, bool keeps);
    void drawMotion(const Images& images, const Frame& frame, const std::array<float, 4>& passed);
    void drawVeil(const Frame& frame, const Target& target, int views);
    void beginPicture(const Picture& picture, int width, int height, int views, std::string_view label);
    static void bindFog(gpu::Device::Bindings& bindings, const Target& target);
    [[nodiscard]] static EyesBlock makeEyes(const Frame& frame) noexcept;
    [[nodiscard]] static std::array<std::array<float, 4>, 2> makePositions(const Frame& frame) noexcept;
    [[nodiscard]] static std::array<float, 4> makeFacing(const Frame& frame) noexcept;
    [[nodiscard]] static std::array<std::array<float, 16>, 2> makePrevious(const Frame& frame) noexcept;
    [[nodiscard]] gpu::Device::Pipeline getNoisePipeline(Program program);
    [[nodiscard]] gpu::Device::Pipeline getPicturePipeline(Program program, int views);
    [[nodiscard]] gpu::Device::Pipeline getMotionPipeline(int views);
    [[nodiscard]] gpu::Device::Pipeline getViewPipeline(Program program, const Target& target, int views);
    [[nodiscard]] const graphics::Shader& getShader();

    // Applies the pipeline with what it reads, or tells that it still compiles, so its triangle does not draw.
    [[nodiscard]] bool beginDraw(gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings);

    template <typename Block> void drawTriangle(const Block& block);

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
