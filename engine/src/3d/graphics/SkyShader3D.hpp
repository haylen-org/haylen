#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics {
class Device;
class ShaderValues;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Draws the skies that shaders of an app or a plugin give an environment, whose sources include `haylen/3d/sky3d.glsl`: behind the surfaces of a view, into both eyes of a pass of two views, into the image of the motion of the view, and into the faces of the cube that the environment bakes. The pipelines live with the shader and compile in the background, so a caller shows what it had until a draw succeeds.
class SkyShader3D final {
  public:
    // What the shader reads of the moment that it draws: the time of the world in seconds, whether the picture lights surfaces, the sun and the moon in the space of the sky, and the rotation of the sky, of length one.
    struct Moment {
        double time = 0.0;
        bool lights = false;
        SkyBodies3D bodies{};
        math::Quat rotation = math::Quat::identity();
    };

    // The pass that a view draws its sky in: the formats of its color and depth, whether its depth is reversed, and its samples.
    struct Target {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
        bool reversedDepth = true;
        int samples = 1;
    };

    // The view: for each of its eyes, one or two, the matrix from a point of its image in clip space to the point on the near plane of a camera at the origin, the scale and the offset that take a pixel to that point, the factor of the light, whether the image holds its light compressed and whether its format holds no light below 0.
    struct View {
        std::span<const math::Mat4> toWorld;
        std::array<float, 4> place{};
        float light = 1.0F;
        bool compresses = false;
        bool unsignedLight = false;
    };

    // The motion of a view: for each of its eyes the matrix from a point of its image in clip space to the point on the near plane of a camera at the origin and the matrix from a direction of the world, now, to the point in clip space where the frame before showed it, the scale and the offset that take a pixel to a point of the image, the size of the view in pixels, and the time of the world in the frame before in seconds.
    struct Motion {
        std::span<const math::Mat4> toWorld;
        std::span<const math::Mat4> toPrevious;
        std::array<float, 4> place{};
        std::array<float, 2> pixels{};
        double timeBefore = 0.0;
    };

    explicit SkyShader3D(graphics::Device& graphics) noexcept : device(graphics) {}

    // Throws `std::invalid_argument` for a shader that reads the parameters of the scene or of the camera, which belong to the materials of surfaces and views.
    static void check(const graphics::Shader& shader);

    // Whether the light that the shader gives depends on the time of the world, or on its sun and moon.
    [[nodiscard]] static bool readsTime(const graphics::Shader& shader);
    [[nodiscard]] static bool readsBodies(const graphics::Shader& shader);

    // Whether the source declares how its sky moves by itself, with `haylen_sky_before`.
    [[nodiscard]] static bool declaresMotion(const graphics::Shader& shader, int views);

    // How far the pipeline that draws a face of a cube came, which the first call starts.
    [[nodiscard]] gpu::Device::PipelineState getFaceState(const graphics::Shader& shader, gpu::Device::PixelFormat format);

    // How far the pipeline that draws the sky in the pass of a view of one or two eyes came, which the first call starts.
    [[nodiscard]] gpu::Device::PipelineState getState(const graphics::Shader& shader, const Target& target, int views);

    // How far the pipeline that draws the motion of the sky of a view of one or two eyes came, which the first call starts and which is ready for a shader that declares no motion.
    [[nodiscard]] gpu::Device::PipelineState getMotionState(const graphics::Shader& shader, gpu::Device::PixelFormat depthFormat, bool reversedDepth, int views);

    // Draws the sky in the pass of a view that has begun, where no surface covers it, once `getState` says that its pipeline is ready.
    void draw(const graphics::Shader& shader, const graphics::ShaderValues& values, const Moment& moment, const View& view, const Target& target);

    // Draws the motion of the sky in the pass that writes the normals and the motion of a view, where no surface covers it, and returns whether it drew, which it does once its pipeline compiled.
    bool drawMotion(const graphics::Shader& shader, const graphics::ShaderValues& values, const Moment& moment, const Motion& motion, gpu::Device::PixelFormat depthFormat, bool reversedDepth);

    // Draws a face of a cube, in the order +X, -X, +Y, -Y, +Z and -Z, in a pass over its pixels that has begun, without the rotation of the sky, once `getFaceState` says that its pipeline is ready.
    void drawFace(const graphics::Shader& shader, const graphics::ShaderValues& values, const Moment& moment, int face, int side, float light, gpu::Device::PixelFormat format);

  private:
    // The blocks of `haylen/3d/sky3d.glsl`, the one of its vertex stage with the matrices of two eyes only in a pass of two views.
    struct FarBlock {
        std::array<float, 4> far{};
    };

    struct EyesBlock {
        std::array<float, 4> far{};
        std::array<std::array<float, 16>, gpu::Device::kMultiviewViews> toWorld{};
    };

    struct MotionBlock {
        std::array<float, 4> far{};
        std::array<float, 4> pixels{};
        std::array<float, 16> toPrevious{};
    };

    struct MotionEyesBlock {
        std::array<float, 4> far{};
        std::array<std::array<float, 16>, gpu::Device::kMultiviewViews> toWorld{};
        std::array<float, 4> pixels{};
        std::array<std::array<float, 16>, gpu::Device::kMultiviewViews> toPrevious{};
    };

    struct SkyBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        std::array<float, 4> turn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> settings{};
        std::array<float, 4> sunToward{};
        std::array<float, 4> sunLight{};
        std::array<float, 4> moonToward{};
        std::array<float, 4> moonLight{};
        float time = 0.0F;
        float lights = 0.0F;
        float side = 0.0F;
        float timeBefore = 0.0F;
    };

    static constexpr int kSkyBlock = 0;
    static constexpr int kVertexBlock = 1;
    static constexpr std::uint64_t kFaceKey = std::uint64_t{1} << 40U;
    static constexpr std::uint64_t kMotionKey = std::uint64_t{1} << 41U;

    [[nodiscard]] gpu::Device::Pipeline getPipeline(const graphics::Shader& shader, const Target& target, int views);
    [[nodiscard]] gpu::Device::Pipeline getFacePipeline(const graphics::Shader& shader, gpu::Device::PixelFormat format);
    [[nodiscard]] gpu::Device::Pipeline getMotionPipeline(const graphics::Shader& shader, gpu::Device::PixelFormat depthFormat, bool reversedDepth, int views);
    [[nodiscard]] static std::string_view getProgramName(int views) noexcept;
    [[nodiscard]] static std::string_view getMotionProgramName(int views) noexcept;
    [[nodiscard]] static SkyBlock makeBlock(const Moment& moment, float light) noexcept;
    [[nodiscard]] static std::array<float, 4> getToward(const SkyBodies3D::Body& body) noexcept;
    [[nodiscard]] static std::array<float, 4> getLight(const SkyBodies3D::Body& body) noexcept;

    // Binds the textures and the uniform blocks of the shader's own that the program declares, and draws the triangle.
    void drawTriangle(const graphics::Shader& shader, const graphics::ShaderValues& values, const graphics::Shader::Program& program, const SkyBlock& block);

    graphics::Device& device;
    std::vector<std::byte> bytes;
};

} // namespace haylen::graphics3d
