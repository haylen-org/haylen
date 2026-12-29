#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/ShaderPipeline.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The flat layers of clouds of the skies of atmospheres, which the package `clouds3d` draws on every device alike. Every layer reads one tile of noise that repeats, which draws once, and the layers of an environment drift over it in each world by their wind as the time of the world runs. The shadow of a layer is a picture of its clouds over the tile, which draws again only when their shape changes, while the wind and the sun move only the place that a light throws it to. Nothing of this exists before an environment has a layer.
class CloudLayers3D final {
  public:
    using Layer = lighting3d::Environment3D::CloudLayer;

    // Where an eye stands in each layer, as `SkySight3D` holds it.
    using Places = std::array<math::DVec3, lighting3d::Environment3D::kMaxCloudLayers>;

    // How the clouds passed by an eye since a moment before: the matrix that takes a direction of the sky toward the closest layer to where the eye saw that cloud then, and the side of the eye that the layer lies on, 1 over it and -1 under it.
    struct WayBack {
        math::Mat4 turn{};
        float side = 1.0F;
    };

    // What the clouds leave of the light of a body of the sky: the share of it that every surface takes, and the picture of the clouds that the light throws on what lies under them, or none where the share alone tells it. The picture repeats over the meters of its area, lies at a height of the world, starts at an offset as a share of the area, and shows by its strength from 0 to 1. It comes in from the top of the clouds down over the meters of their passage, so what stands in clouds with a body takes the shadow of those above it.
    struct Shadow {
        float light = 1.0F;
        graphics::Texture picture{};
        float area = 1.0F;
        float level = 0.0F;
        float top = 0.0F;
        float passage = kPassage;
        math::Vec2 offset{};
        float strength = 0.0F;
    };

    // The block of the clouds, whose numbers `haylen/3d/clouds3d.glsl` describes.
    struct Block {
        AirOptics3D::Numbers air{};
        std::array<float, 4> eye{};
        std::array<std::array<float, 4>, 2> toward{};
        std::array<std::array<float, 4>, 2> light{};
        std::array<std::array<float, 4>, 2> place{};
        std::array<std::array<float, 4>, 2> shape{};
        std::array<std::array<float, 4>, 2> color{};

        friend bool operator==(const Block&, const Block&) = default;
    };

    // The feature of the variants of the programs of the sky that show clouds, which only a world with clouds makes.
    static constexpr std::string_view kFeature = "clouds";

    // The layers that a block holds: all of them in their flat form, those that a view which marches through the clouds with a body draws behind them, with the flat form of these last where the march gives way to it, and the flat one that lies between the eye and them.
    enum class Share : std::uint8_t {
        Flat,
        Behind,
        Before,
    };

    // The binding of the block, beside that of the lights of a view, and the first of the three textures of the clouds, in the programs of the sky and of its bake.
    static constexpr int kBlock = 4;
    static constexpr std::size_t kTextures = 2;

    // The side of the shadow of a layer in texels at most, whose clouds are blurred by the width of the sun anyway.
    static constexpr int kMaxShadowSide = 512;

    // The frames that the drift and the shadow of an environment stay without use.
    static constexpr std::uint64_t kKeptFrames = 120;

    // The meters around a layer over which it fades from the view of an eye that passes through it, and under it over which its shadow comes in, at least, since the shadow of clouds with a body comes in over their whole thickness.
    static constexpr float kPassage = 50.0F;

    // The clouds along the side of the tile, which the size of a cloud of a layer stretches over the meters.
    static constexpr float kClouds = 16.0F;

    CloudLayers3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, int shadowSide);

    // Whether the sky of an environment shows any cloud, and whether the wind moves one.
    [[nodiscard]] static bool isVisible(const lighting3d::Environment3D::Options& options) noexcept;
    [[nodiscard]] static bool isMoving(const lighting3d::Environment3D::Options& options) noexcept;

    // Whether the clouds passed by an eye far enough since a moment before to move by an angle in radians in its sky.
    [[nodiscard]] static bool haveMoved(const lighting3d::Environment3D::Options& options, const Places& before, const Places& now, double angle) noexcept;

    // The share of the light of the sun and the moon that all the layers let through on average.
    [[nodiscard]] static float getMeanLight(const lighting3d::Environment3D::Options& options) noexcept;

    // Tells a sight where its eye stands in each layer of an environment, whose clouds drift on to the time of the sight since a frame asked last, so a wind that changes never makes them jump. A view that stands at an earlier time, such as that of a capture, takes them back to it.
    void place(SkySight3D& sight, const lighting3d::Environment3D& environment, std::uint64_t frame);

    // What the clouds of an environment leave of the light of a body, after `place` in the same frame. A light that throws a picture already, or that comes in low, takes the mean of the clouds.
    [[nodiscard]] Shadow findShadow(const lighting3d::Environment3D& environment, const SkySight3D& sight, const SkyBodies3D::Body& body, bool throwsPicture) const;

    // The block and the textures that lay a share of the clouds of an environment over the sky of a sight. The layer with a body is the last one of the clouds behind.
    [[nodiscard]] static Block makeBlock(const lighting3d::Environment3D::Options& options, const SkySight3D& sight, float scale, Share share) noexcept;

    // Whether a flat layer lies between the eye of a sight and the visible layer with a body.
    [[nodiscard]] static bool isVeiled(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept;
    void bind(gpu::Device::Bindings& bindings, const AirTables3D::Sky& sky) const;

    // The way back of the clouds of an environment with a visible layer. A pixel holds one motion, so where two layers show it is that of the one closest to the eye, which passes by faster.
    [[nodiscard]] static WayBack getWayBack(const lighting3d::Environment3D::Options& options, const Places& now, const Places& before) noexcept;

    // Whether the programs of the pictures compiled, which the first call starts in the background. Until then no light throws a picture and no sky shows the clouds.
    [[nodiscard]] bool isReady();

    // Draws the tile and the shadows that wait, before anything of the frame reads them, once their programs are ready.
    void draw();

    // Lets go of what no frame asked for in the last `kKeptFrames` frames.
    void endFrame(std::uint64_t frame);

    // Draws every picture again on the GPU device that replaced a lost one.
    void refill() noexcept;

  private:
    // The layers of an environment in one world: the time up to which they drifted, how far each one did in meters, and the shadow of the first one with the coverage, the density and the strength that it holds.
    struct Field {
        const RenderWorld3D* world = nullptr;
        std::uint32_t environment = 0;
        std::uint64_t usedFrame = 0;
        double time = 0.0;
        Places drift{};
        std::array<float, 4> shape{};
        bool waits = false;
        graphics::RenderTarget shadow{};
    };

    // The programs in the order of `kPrograms`.
    enum class Picture : std::uint8_t {
        Tile,
        Shadow,
    };

    static constexpr std::array<std::string_view, 2> kPrograms{"clouds3d_tile", "clouds3d_shadow"};
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba8;

    // The side of the tile in texels with its mip levels.
    static constexpr int kTileSide = 1024;
    static constexpr int kTileLevels = 11;

    // How far the second layer starts from the first one on the tile, as a share of it, so two layers of the same size never lie over each other.
    static constexpr double kApart = 0.381966;

    // The numbers of the thickness of a cloud that the shaders hold too: how far over the least shape that shows a cloud reaches its whole thickness, and how fast its light fades with it.
    static constexpr float kEdge = 0.35F;
    static constexpr float kPass = 0.35F;

    // How far a light climbs in each meter as it begins to throw the picture, whose clouds stretch without end below, and as it throws the whole of it.
    static constexpr float kLowLight = 0.1F;
    static constexpr float kHighLight = 0.3F;

    // The meters between an eye and a layer that count for the way back at least, since the clouds beside an eye pass by without end, and those that count for how far the clouds moved in the sky.
    static constexpr double kLeastRise = 1.0;
    static constexpr double kNearRise = 500.0;

    [[nodiscard]] Field& find(const RenderWorld3D* world, std::uint32_t environment, std::uint64_t frame);
    [[nodiscard]] static double getAway(const Layer& layer, double rise) noexcept;
    [[nodiscard]] static const Layer* getCaster(const lighting3d::Environment3D::Options& options) noexcept;

    // The share of the light that the clouds of a layer let through on average, and the mean thickness from 0 to 1 where they cover the sky.
    [[nodiscard]] static float getMeanLight(const Layer& layer) noexcept;
    [[nodiscard]] static float getMeanThickness(const Layer& layer) noexcept;
    [[nodiscard]] static float getSharedOffset(double meters, double area, std::size_t layer) noexcept;
    void drawTile();
    void drawShadow(Field& field);
    void beginPicture(gpu::Device::Image image, int side, Picture picture);
    void endPicture();

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    // The pipeline of each program in the order of `kPrograms`, made as the first sky with clouds asks for them.
    std::vector<graphics::ShaderPipeline> pipelines;
    int side;
    graphics::GpuObject<gpu::Device::Image> tile{};
    bool tileWaits = false;
    std::vector<Field> fields;
};

} // namespace haylen::graphics3d
