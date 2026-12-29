#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/ShaderPipeline.hpp"

namespace haylen::graphics3d {

// The tables of the skies of atmospheres, which the package `atmosphere3d` draws on every device alike. Two small tables hold what an air lets through and what it scatters more than once, and draw only when the air changes. A third one holds the whole sky as an eye sees it, one for each height of an eye in a world, and draws again when the sun, the moon or the height change.
class AirTables3D final {
  public:
    // The sky of an eye: its table, the light that takes what the table holds to the light of the sky, how far a direction that looks at the horizon climbs in each meter, and the rows of the table, which place a direction in it. The two tables of the air tell what the air lets through and what it scatters more than once.
    struct Sky {
        gpu::Device::Image table{};
        float scale = 0.0F;
        float horizon = 0.0F;
        float rows = 0.0F;
        gpu::Device::Image through{};
        gpu::Device::Image scattered{};
    };

    static constexpr int kSkyWidth = 256;
    static constexpr int kSkyRows = 128;

    // The frames that a table stays without use.
    static constexpr std::uint64_t kKeptFrames = 120;

    AirTables3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages);

    // Returns the sky that a sight sees through an atmosphere, whose table `draw` fills before anything of the frame reads it. Eyes of one world at about the same height share a table.
    [[nodiscard]] Sky request(const lighting3d::Environment3D::Atmosphere& atmosphere, const SkySight3D& sight, std::uint64_t frame);

    // Whether the programs of the tables compiled, which the first call starts in the background.
    [[nodiscard]] bool isReady();

    // Draws the tables that the frame asked for and that hold another air or another sky, once their programs are ready.
    void draw(std::uint64_t frame);

    // Lets go of the tables that no frame asked for in the last `kKeptFrames` frames.
    void endFrame(std::uint64_t frame);

    // Draws every table again on the GPU device that replaced a lost one.
    void refill() noexcept;

  private:
    struct Air {
        lighting3d::Environment3D::Atmosphere atmosphere{};
        std::uint64_t usedFrame = 0;
        bool waits = true;
        graphics::GpuObject<gpu::Device::Image> through{};
        graphics::GpuObject<gpu::Device::Image> scattered{};
    };

    struct View {
        lighting3d::Environment3D::Atmosphere atmosphere{};
        SkySight3D sight{};
        std::uint64_t usedFrame = 0;
        bool waits = true;
        float scale = 0.0F;
        graphics::GpuObject<gpu::Device::Image> table{};
    };

    // The blocks of the programs, whose numbers `atmosphere3d.glsl` describes.
    struct SkyBlock {
        std::array<float, 4> eye{};
        std::array<std::array<float, 4>, 2> toward{};
        std::array<std::array<float, 4>, 2> light{};
    };

    // The programs in the order of `kPrograms`.
    enum class Table : std::uint8_t {
        Through,
        Scattered,
        Sky,
    };

    static constexpr std::array<std::string_view, 3> kPrograms{"atmosphere3d_through", "atmosphere3d_scattered", "atmosphere3d_sky"};
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba16Float;

    // The bindings of the programs: the air, the turn of the vertex stage and the sky.
    static constexpr int kAirBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr int kSkyBlock = 2;

    // The sizes of the tables of the air, which the shaders hold too.
    static constexpr int kThroughWidth = 256;
    static constexpr int kThroughRows = 64;
    static constexpr int kScatteredSide = 32;

    // How far an eye rises or sinks, in meters or as a share of its height, before the sky that it sees draws again.
    static constexpr double kNearMeters = 1.0;
    static constexpr double kNearShare = 0.001;

    [[nodiscard]] Air& findAir(const lighting3d::Environment3D::Atmosphere& atmosphere, std::uint64_t frame);
    [[nodiscard]] View& findView(const lighting3d::Environment3D::Atmosphere& atmosphere, const SkySight3D& sight, std::uint64_t frame);
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeTable(int width, int rows, std::string_view label);
    void drawAir(Air& air);
    void drawView(View& view, const Air& air);
    void beginTable(gpu::Device::Image image, int width, int rows, Table table);
    void endTable();

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    // The pipeline of each program in the order of `kPrograms`, made as the first sky of an atmosphere asks for them.
    std::vector<graphics::ShaderPipeline> pipelines;
    std::vector<Air> airs;
    std::vector<View> views;
};

} // namespace haylen::graphics3d
