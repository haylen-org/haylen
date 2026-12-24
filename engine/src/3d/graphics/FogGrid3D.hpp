#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "3d/graphics/ViewRays3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The grid of one view that holds the fog between its eye and everything it sees, which the programs of `foggrid3d.glsl` fill in every frame from the fog and the lights of the view, and which its surfaces, its background, its splats and its paths read through `haylen/3d/media3d.glsl`. Its cells split the image into squares of its pixels at its whole size, whatever the resolution scale of the view, with a margin of a cell around it, and the distance from the eye into slices that grow with it. A view that jitters its samples also moves the samples of the grid in every frame and keeps most of the light of the frame before, so the grid shows more detail than its cells hold.
class FogGrid3D final {
  public:
    // The bytes of the block of the programs for each eye.
    static constexpr std::size_t kEyeBlockSize = 2 * gpu::Device::kUniformBufferAlignment;

    // The programs that every grid of a renderer shares.
    class Programs final {
      public:
        Programs(graphics::Device& graphics, const Shaders3D& packages);

        // Whether the programs of a view with or without shadows compiled. The first call starts both in the background, so a light that starts to cast shadows finds its program ready.
        [[nodiscard]] bool isReady(graphics::Device& graphics, bool shadows) const;

      private:
        friend class FogGrid3D;

        graphics::Shader shader;
        graphics::ComputeProgram light;
        graphics::ComputeProgram march;

        // Only an app that draws shadows carries this one.
        std::optional<graphics::ComputeProgram> shadowed;
    };

    // The matrices of an eye of the view without jitter, in this frame and in the one before.
    struct Eye {
        math::Mat4 viewMatrix{};
        math::Mat4 projection{};
        math::Mat4 previousViewMatrix{};
        math::Mat4 previousProjection{};
    };

    // What the grid of a frame spans: the size of the view in pixels, the pixels that it draws along each pixel of its image at its whole size, the place of the view in the image that it draws a part of, the meters that the grid reaches, the matrix from the world to the image of the clusters of the lights, whether the frame moves its samples, whether the slot of the view drew the frame before, the count of the frames that it drew and the exposure of the view.
    struct Frame {
        std::span<const Eye> eyes;
        int width = 1;
        int height = 1;
        float scale = 1.0F;
        int left = 0;
        int top = 0;
        float reach = 1.0F;
        Quality3D::Fog quality{};
        math::Mat4 clusters{};
        bool jitters = false;
        bool continues = false;
        std::uint64_t number = 0;
        float exposure = 1.0F;
    };

    // What the programs read of the view: the blocks of its lights and, for a view with shadows, of its shadows, the records and the clusters of its lights, the atlas of the shadows with its sampler, the layers of the light, the pictures of the cookies and the sampler that blends texels.
    struct Lights {
        gpu::Device::Buffer lights{};
        gpu::Device::Buffer shadows{};
        gpu::Device::Buffer records{};
        gpu::Device::Buffer clusters{};
        gpu::Device::Image atlas{};
        gpu::Device::Sampler atlasSampler{};
        gpu::Device::Image layers{};
        gpu::Device::Image cookies{};
        gpu::Device::Sampler linearSampler{};
        bool shadowed = false;
    };

    // The two vectors of the lights block of the view that tell its programs where the cells of the grid lie.
    struct Place {
        std::array<float, 4> grid{};
        std::array<float, 4> size{};
    };

    // Whether the device runs the programs. Every device with compute programs reads at least `gpu::Device::kMinStorageBuffers` storage buffers in each stage, as many as a program of the grid or a fragment stage that reads the grid takes.
    [[nodiscard]] static bool runs(const gpu::Device::Capabilities& capabilities) noexcept;

    // Lays the grid of the frame out, makes the buffers it needs and writes the blocks of its programs, before the passes of the frame, and returns where its cells lie.
    Place plan(graphics::Device& device, const Frame& frame);

    // Lets go of what the cells hold, so the next frame starts without the light of the frames before, such as after frames that filled no grid.
    void forget() noexcept;

    // Fills the grid in a compute pass, once the shadows of the view drew.
    void fill(graphics::Device& device, graphics::FrameComposer& composer, const Programs& programs, const Lights& lights) const;

    // The cells that the programs of the view read.
    [[nodiscard]] gpu::Device::Buffer getCells() const noexcept {
        return gathered.getGpuBuffer();
    }

  private:
    // How the cells of a frame lie: the size of the view in pixels, the pixels of the view along each side of a cell, the columns, rows and slices, the place of the corner of the image across the columns and down the rows, and the meters that they reach.
    struct Layout {
        std::array<int, 2> image{};
        float side = 1.0F;
        std::array<int, 3> size{};
        std::array<float, 2> corner{};
        float reach = 1.0F;

        [[nodiscard]] std::size_t count() const noexcept {
            return static_cast<std::size_t>(size[0]) * static_cast<std::size_t>(size[1]) * static_cast<std::size_t>(size[2]);
        }
        [[nodiscard]] std::array<float, 4> getSize() const noexcept;
    };

    // The uniform block of the programs, laid out under the std140 rules as `foggrid3d_params_block` of `foggrid3d.glsl` declares it.
    struct Block {
        ViewRays3D rays{};
        std::array<float, 4> grid{};
        std::array<float, 4> size{};
        std::array<float, 4> pastGrid{};
        std::array<float, 4> pastSize{};
        std::array<float, 16> pastClip{};
        std::array<float, 4> pastEye{};
        std::array<float, 4> pastForward{};
        std::array<float, 16> clusterClip{};
        std::array<float, 4> clusterPixels{};
        std::array<float, 4> shift{};
        std::array<float, 4> exposure{};
    };

    static constexpr std::size_t kEyes = 2;
    static constexpr std::size_t kCellBytes = 8;
    static_assert(sizeof(Block) == 23 * 4 * sizeof(float) && sizeof(Block) <= kEyeBlockSize);

    // How many of its slices lie in each doubling of the distance once the first ones grew, for slices that take 25 times as many meters at the reach of the grid as at the eye, which match `haylen_media_slices` of `media3d.glsl`.
    static constexpr float kDoublings = 4.64385619F;

    // The share of its light that a cell keeps of the frame before, about the mean of the last twelve frames.
    static constexpr float kKept = 0.85F;

    // The invocations of a workgroup of each program along the sides of the grid.
    static constexpr int kLightSide = 4;
    static constexpr int kMarchSide = 8;

    // The slots of the programs, and the storage buffers that the filling of the cells binds and the fragment stage reads.
    static constexpr std::size_t kParamsBlock = 0;
    static constexpr std::size_t kLightsBlock = 3;
    static constexpr std::size_t kShadowsBlock = 4;
    static constexpr std::size_t kRecordsStorage = 0;
    static constexpr std::size_t kClustersStorage = 1;
    static constexpr std::size_t kCellsStorage = 2;
    static constexpr std::size_t kPastStorage = 4;
    static constexpr std::size_t kGatheredStorage = 6;
    static constexpr std::size_t kAtlasSlot = 5;
    static constexpr std::size_t kLayersSlot = 7;
    static constexpr std::size_t kLinearSamplerSlot = 9;
    static constexpr std::size_t kCookiesSlot = 13;

    [[nodiscard]] static Layout arrange(const Frame& frame, std::size_t largestBuffer) noexcept;
    [[nodiscard]] static Block makeBlock(const Frame& frame, const Eye& eye);

    // The place of the samples of a frame inside their cells, from the middle, along the sides and the depth.
    [[nodiscard]] static std::array<float, 3> getShift(std::uint64_t number) noexcept;
    [[nodiscard]] static int divide(int value, int size) noexcept;
    static void reserve(graphics::Device& device, graphics::Buffer& buffer, std::size_t bytes, std::string_view label);

    // The light of the cells of this frame and of the one before, which swap in every frame, with how those of the frame before lie and their exposure, and the fog that they gather up to each cell.
    std::array<graphics::Buffer, 2> cells;
    graphics::Buffer gathered;
    graphics::Buffer params;
    std::size_t current = 0;
    std::size_t eyes = 0;
    Layout layout{};
    float exposure = 1.0F;
};

} // namespace haylen::graphics3d
