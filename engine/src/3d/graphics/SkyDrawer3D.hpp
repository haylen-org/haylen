#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/SkyShader3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Draws what lies behind the surfaces of a view, an image, an environment, an atmosphere or a sky shader, with its fog, its depth and its motion.
class SkyDrawer3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        EnvironmentBaker3D& environments;
        SkyShader3D& skyShaders;
        const DrawBinder3D& binder;
    };

    explicit SkyDrawer3D(const Parts& parts) noexcept : shared(parts.shared), environments(parts.environments), skyShaders(parts.skyShaders), binder(parts.binder) {}

    void drawSky(ViewState3D& view);
    void drawBackgroundDepth(const ViewState3D& view);

    // Whether the pipeline of the motion that a shader gives the sky of a view still compiles, which the first call starts, in a view that follows motion.
    [[nodiscard]] bool awaitsSkyMotion(const ViewState3D& view, const graphics::Shader& shader);

    // Gives the lights of the sun and the moon the light that arrives. Returns whether one of them shines.
    static bool dimBodies(const SkySight3D& sight, const std::array<math::Vec3, 2>& arriving, std::span<lighting3d::Light3D> lights);

    // The motion of the sky of a view since the frame before, which the G-buffer keeps for the pixels without a surface. The matrix takes a point of the view in clip space to where the frame before showed that point of the sky, and is empty for a sky that stayed where it was.
    void drawSkyMotion(ViewState3D& view);

  private:
    // The blocks of the program of the background image, whose numbers `sky3d.glsl` describes.
    struct SkyBlock {
        std::array<float, 4> across{};
        std::array<float, 4> down{};
        std::array<float, 4> settings{};
        std::array<float, 4> pixels{};
        std::array<float, 4> stereo{};
    };

    struct SkyDepthBlock {
        std::array<float, 4> farDepth{};
    };

    struct BackgroundDepthBlock {
        SkyBlock image{};
        std::array<float, 4> depthAcross{};
        std::array<float, 4> depthDown{};
        std::array<float, 4> depthTerms{};
        std::array<float, 4> depthPlace{};
    };

    // The blocks of the background image and of its depth in a pass of two views, with the rows, the settings and the terms of each eye.
    struct SkyStereoBlock {
        std::array<std::array<float, 4>, 2> across{};
        std::array<std::array<float, 4>, 2> down{};
        std::array<std::array<float, 4>, 2> settings{};
        std::array<float, 4> pixels{};
        std::array<std::array<float, 4>, 2> stereo{};
    };

    struct BackgroundDepthStereoBlock {
        SkyStereoBlock image{};
        std::array<std::array<float, 4>, 2> depthAcross{};
        std::array<std::array<float, 4>, 2> depthDown{};
        std::array<std::array<float, 4>, 2> depthTerms{};
        std::array<float, 4> depthPlace{};
    };

    // The block of the vertex stage of the sky in a pass of two views, which also holds the matrix of each eye from the corners of its view to the near plane in the world, turned without the position of the eye.
    struct SkyStereoDepthBlock {
        std::array<float, 4> farDepth{};
        std::array<std::array<float, 16>, 2> eyeToWorld{};
    };

    // The block of the motion of the sky, whose numbers `skymotion3d.glsl` describes, and the block of a pass of two views, with the matrix of each eye.
    struct SkyMotionBlock {
        std::array<float, 4> pixels{};
        std::array<float, 16> toPrevious{};
    };

    struct SkyMotionStereoBlock {
        std::array<float, 4> pixels{};
        std::array<std::array<float, 16>, 2> toPrevious{};
    };

    struct SkyGroundMotionBlock {
        std::array<float, 4> pixels{};
        std::array<float, 4> ground{};
        std::array<float, 16> toWorld{};
        std::array<float, 16> toPrevious{};
        std::array<float, 4> eye{};
    };

    struct SkyGroundMotionStereoBlock {
        std::array<float, 4> pixels{};
        std::array<float, 4> ground{};
        std::array<std::array<float, 16>, 2> toWorld{};
        std::array<std::array<float, 16>, 2> toPrevious{};
        std::array<std::array<float, 4>, 2> eye{};
    };

    struct SkyCloudsMotionBlock {
        std::array<float, 4> pixels{};
        std::array<float, 16> toPrevious{};
        std::array<float, 16> cloudsToPrevious{};
        std::array<float, 4> cloudsSide{};
    };

    struct SkyCloudsMotionStereoBlock {
        std::array<float, 4> pixels{};
        std::array<std::array<float, 16>, 2> toPrevious{};
        std::array<std::array<float, 16>, 2> cloudsToPrevious{};
        std::array<std::array<float, 4>, 2> cloudsSide{};
    };

    // Where the frame before showed the sky of a view and its clouds, the side of the eye that the clouds lie on, 1 over it and -1 under it, and whether the frame before showed any of it elsewhere.
    struct SkyMotion {
        math::Mat4 toPrevious;
        math::Mat4 cloudsToPrevious;
        float side = 1.0F;
        bool moved = false;
    };

    // The programs of the motion of the sky: that of a sky far away, of one that lies on a ground and of one with clouds.
    enum class SkyMotionProgram : std::uint8_t {
        Far,
        Ground,
        Clouds,
    };

    // Their names, each without and with `stereo`.
    static constexpr std::array<std::string_view, 6> kSkyMotionPrograms{"skymotion3d", "skymotion3d_stereo", "skymotion3d_ground", "skymotion3d_ground_stereo", "skymotion3d_clouds", "skymotion3d_stereo_clouds"};

    struct SkyEnvironmentBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        std::array<float, 4> settings{};
        std::array<float, 4> turn{};
    };

    struct SkyGroundBlock {
        SkyEnvironmentBlock environment{};
        std::array<float, 4> ground{};
        std::array<std::array<float, 4>, 2> eye{};
    };

    struct SkyBodiesBlock {
        SkyEnvironmentBlock environment{};
        std::array<float, 4> sky{};
        std::array<std::array<float, 4>, 2> toward{};
        std::array<std::array<float, 4>, 2> disk{};
        std::array<std::array<float, 4>, 2> slope{};
        std::array<std::array<float, 4>, 2> bend{};
        std::array<float, 4> sunward{};
        std::array<float, 4> starTurn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> starAir{};
    };

    struct SkyPanoramaBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        SkyBlock image{};
        std::array<float, 4> turn{};
    };

    struct SkyPanoramaStereoBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        SkyStereoBlock image{};
        std::array<std::array<float, 4>, 2> turn{};
    };

    struct SkyFogBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        std::array<float, 4> facing{};
    };

    // The programs of the sky queue: the flat background image, a panorama of the background around the view, the background of the environment, the one whose sky lies on a ground, that of an environment whose sky holds the sun and the moon of the world, that of one whose clouds pass in front of them and the fog in front of the background.
    enum class SkyProgram : std::uint8_t {
        Image,
        Panorama,
        Environment,
        Ground,
        Bodies,
        CloudyBodies,
        Fog,
    };

    // The names of the programs of the sky queue, each without and with `stereo`, in the order of `SkyDrawer3D::SkyProgram`.
    static constexpr std::array<std::string_view, 14> kSkyPrograms{"sky3d_image", "sky3d_image_stereo", "sky3d_panorama", "sky3d_panorama_stereo", "sky3d_environment", "sky3d_environment_stereo", "sky3d_ground", "sky3d_ground_stereo", "sky3d_bodies", "sky3d_bodies_stereo", "sky3d_bodies_clouds", "sky3d_bodies_stereo_clouds", "sky3d_fog", "sky3d_fog_stereo"};

    // The angle in radians that the strongest blur of a background spreads the disks of the sun and the moon over, and the darkest share of their light that the air lets through.
    static constexpr float kBlurredDisk = 0.35F;
    static constexpr float kDarkestShare = 1e-20F;
    static constexpr int kSkyEyesBlock = 2;

    void loadSkyShader();
    void drawBackgroundFog(const ViewState3D& view);
    void drawBackground(ViewState3D& view);
    [[nodiscard]] math::Mat3 getBackgroundPlace(const ViewState3D& view, bool fitsImage) const;
    [[nodiscard]] SkyBlock getSkyBlock(const ViewState3D& view, const math::Mat3& place) const;
    [[nodiscard]] BackgroundDepthBlock getBackgroundDepthBlock(const ViewState3D& view) const;
    void drawEnvironmentBackground(ViewState3D& view);

    // Draws the background of a view with the shader of its sky and returns whether it drew, which it does once its pipeline compiled.
    [[nodiscard]] bool drawSkyShader(ViewState3D& view);
    [[nodiscard]] static SkyShader3D::Moment getSkyMoment(const ViewState3D& view);
    void drawPanoramaBackground(const ViewState3D& view);
    [[nodiscard]] static SkyStereoBlock joinSkyBlocks(const SkyBlock& first, const SkyBlock& second) noexcept;
    [[nodiscard]] static std::array<float, 4> getPanoramaTurn(const Camera3D::Background& background) noexcept;
    [[nodiscard]] SkyBodiesBlock makeBodiesBlock(const ViewState3D& view, const SkyEnvironmentBlock& environment) const;
    [[nodiscard]] gpu::Device::Pipeline getSkyPipeline(const ViewState3D& view, SkyProgram program);
    [[nodiscard]] gpu::Device::Pipeline getBackgroundDepthPipeline(const ViewState3D& view, bool showsImage);

    // Draws the motion that the shader of a sky declares, with that of the view, and returns whether it drew.
    [[nodiscard]] bool drawSkyShaderMotion(const ViewState3D& view, const SkyMotion& first, const SkyMotion& second);
    void applyGroundMotion(const ViewState3D& view, const std::array<float, 4>& pixels, const lighting3d::Environment3D::Ground& ground, const SkyMotion& first, const SkyMotion& second);
    [[nodiscard]] SkyMotion findSkyMotion(ViewState3D& view) const;
    [[nodiscard]] gpu::Device::Pipeline getSkyMotionPipeline(const ViewState3D& view, SkyMotionProgram program);
    void applyCloudsMotion(const ViewState3D& view, const std::array<float, 4>& pixels, const SkyMotion& first, const SkyMotion& second);
    [[nodiscard]] static std::array<float, 4> getCloudsSide(const math::Mat4& toWorld, float side) noexcept;
    [[nodiscard]] SkyStereoDepthBlock makeSkyStereoBlock(const ViewState3D& view) const;

    RendererState3D& shared;
    EnvironmentBaker3D& environments;
    SkyShader3D& skyShaders;
    const DrawBinder3D& binder;
    std::optional<graphics::Shader> skyShader;
};

} // namespace haylen::graphics3d
