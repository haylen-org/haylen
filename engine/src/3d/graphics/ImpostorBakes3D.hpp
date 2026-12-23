#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ImpostorViews3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

class Shaders3D;

// The impostors that the app bakes while it runs. One bake runs at a time: the views of its model draw over as many frames as they need, each as a view of the renderer in a world that holds the model alone, and the values of its surfaces go into the images of the impostor, whose smaller mip levels fill after the last view. The images live on the GPU alone, so a bake keeps its mesh and its materials while something outside holds one of its images, and draws them again once another GPU device replaced a lost one.
class ImpostorBakes3D final {
  public:
    using Callback = std::function<void(const std::optional<Impostor3D::Baked>& baked, const std::string& error)>;

    // What a bake shows, and whether levels of its mesh or of the textures of its materials load as views ask for them, which its views then wait for.
    struct Subject {
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
        Impostor3D::Options options{};
        bool streams = false;
    };

    // The view of an impostor that a view of the renderer draws: the bake by its number and the place of the view in the grid, in rows from the top.
    struct Slot {
        std::uint64_t bake = 0;
        std::size_t cell = 0;
    };

    struct Cell {
        Slot slot{};
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        int side = 0;
    };

    // The images of the values that the surfaces of a view draw, in the order of `kValues`.
    static constexpr std::size_t kValues = 3;

    // What a view of the renderer drew of a cell besides its values: its depth, its normals with the roughness, the numbers that place its pixels and the depth where nothing drew.
    struct Drawn {
        gpu::Device::Image depth{};
        gpu::Device::Image normals{};
        ViewEffect3D::Reconstruction reconstruction{};
        float emptyDepth = 0.0F;
    };

    ImpostorBakes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) noexcept;

    // Throws `std::invalid_argument` for options out of range, images larger than the device holds or a mesh without a size, and makes the images of the bake.
    void add(Subject subject, Callback done, core::Lifetime owner);

    // Lets go of the bakes whose owner ended before they finished and of those whose images nothing outside holds.
    void collect();

    // Hands the bakes whose last view drew to who asked for them.
    void deliver();

    // The views that the frame draws of the bake that runs.
    [[nodiscard]] std::vector<Cell> takeCells();

    // Ends the bake that runs with the sentence that says why it cannot draw.
    void fail(const std::string& reason);

    // The image that a view draws one of the values of its surfaces into, which the views of a frame use one after another.
    [[nodiscard]] gpu::Device::Image getValues(std::size_t value) const noexcept {
        return values[value].get();
    }

    // Writes what a view drew into its place in the images of its bake, and fills their smaller mip levels after the last one.
    void write(const Slot& slot, const Drawn& drawn);

    // Whether a bake has views to draw or waits for the frame that hands it out.
    [[nodiscard]] bool isBaking() const noexcept;

    // Draws every bake again, since its images went with their GPU device.
    void forget() noexcept;

  private:
    // The samples along each side of a pixel of an impostor, the most views that a frame draws and the most pixels that they cover together, one view at least.
    static constexpr int kSamples = 2;
    static constexpr std::size_t kMostViews = 8;
    static constexpr std::size_t kMostPixels = std::size_t{1024} * 1024;

    // The images of a bake: its colors with their coverage, its normals with the depth, and its occlusion, roughness and metallic share.
    static constexpr std::size_t kColors = 0;
    static constexpr std::size_t kNormals = 1;
    static constexpr std::size_t kSurfaces = 2;
    static constexpr std::array<gpu::Device::PixelFormat, 3> kFormats{gpu::Device::PixelFormat::Rgba8Srgb, gpu::Device::PixelFormat::Rgba8, gpu::Device::PixelFormat::Rgba8};

    struct Bake {
        std::uint64_t number = 0;
        Subject subject{};
        std::shared_ptr<RenderWorld3D> world{};
        std::array<graphics::RenderTarget, 3> images{};
        float radius = 0.0F;

        // The cells that drew and their count, whether a view drew since the bake started, which asks for the streamed levels, whether those levels arrived, and whether the app still waits for the bake.
        std::vector<std::uint8_t> drawn{};
        std::size_t drawnCount = 0;
        bool warmed = false;
        bool settled = false;
        bool asked = true;
        Callback done{};
        core::Lifetime owner{};

        [[nodiscard]] bool isDrawn() const noexcept {
            return drawnCount == drawn.size();
        }
    };

    struct Block {
        std::array<float, 4> place{};
        std::array<float, 4> toward{};
        std::array<float, 4> empty{};
        std::array<float, 4> size{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
    };

    static constexpr std::string_view kProgram = "impostorbake3d";
    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;

    [[nodiscard]] Bake* findRunning() noexcept;
    [[nodiscard]] static bool isHeld(const Bake& bake) noexcept;
    [[nodiscard]] static ImpostorViews3D::Frame getFrame(const Bake& bake, std::size_t cell) noexcept;
    [[nodiscard]] static math::Rect2D getPlace(const Bake& bake, std::size_t cell) noexcept;
    [[nodiscard]] static std::shared_ptr<RenderWorld3D> makeWorld(const Subject& subject);
    [[nodiscard]] static Camera3D makeCamera(const Bake& bake, std::size_t cell);
    [[nodiscard]] Impostor3D::Baked finish(const Bake& bake) const;
    void prepareValues(int side);
    [[nodiscard]] gpu::Device::Pipeline getPipeline();

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    std::vector<Bake> bakes;
    std::array<graphics::GpuObject<gpu::Device::Image>, kValues> values;
    int valuesSide = 0;
    std::optional<graphics::Shader> shader;
    std::uint64_t bakeNumber = 0;
};

} // namespace haylen::graphics3d
