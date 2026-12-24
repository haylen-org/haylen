#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "3d/graphics/SplatOrder3D.hpp"
#include "3d/graphics/SplatOrders3D.hpp"
#include "3d/graphics/SplatSorter3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class PipelineWaits;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// Draws the clouds of splats of 3D views through the programs of the package `splat3d`: the splats of a cloud in the order of a view into the layer of the clouds of the view, whose splats blend in the color space of the cloud, or their alpha into the reactive mask and the masks of the post chain, and the layer over the light of the view. Each draw takes the shared indices of 128 quads once for each 128 places of the order, so no cloud keeps vertices of its own.
class SplatDrawer3D final {
  public:
    // What a draw writes: the premultiplied color of the splats, their alpha alone, or their alpha with the share of it that no surface of the G-buffer hides.
    enum class Part : std::uint8_t {
        Color,
        Coverage,
        Seen,
    };

    struct Eye {
        math::Mat4 viewProjection = math::Mat4::identity();
        math::Vec3 position{};
    };

    // The view that a pass draws: its eyes, two in a pass of two views, the direction that its rays run along when they run in parallel, its size in pixels, the numbers of its depth and of its logarithmic depth, whose first number is 0 without it, and the block of its lights, which holds its fog, with the cells of the grid of that fog on the modern tier, which the part `Color` reads.
    struct Look {
        std::array<Eye, 2> eyes{};
        int views = 1;
        std::optional<math::Vec3> rays{};
        int width = 0;
        int height = 0;
        std::array<float, 4> depthNumbers{};
        std::array<float, 4> logDepth{};
        gpu::Device::Buffer lights{};
        gpu::Device::Buffer fogCells{};
    };

    // The image that a pass draws into, with the format of its depth, and the depth of the G-buffer that the part `Seen` reads and the share of a distance that a splat may lie behind a surface and still count as in sight.
    struct Target {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
        int samples = 1;
        gpu::Device::Image sceneDepth{};
        float tolerance = 0.0F;
    };

    // The layer of the clouds of a view that a pass lays over the light of the view, with whether the view keeps its light compressed and the light that its blended surfaces add in a second image.
    struct Layer {
        gpu::Device::Image image{};
        SplatData3D::ColorSpace colorSpace = SplatData3D::ColorSpace::Srgb;
        bool compresses = false;
        bool adds = false;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
        int samples = 1;
        int views = 1;
    };

    // The depth of the views tells whether nearer surfaces hold the larger depth.
    SplatDrawer3D(graphics::Device& device, const Shaders3D& shaders, bool reversedDepth);

    // What orders the clouds of the views of the frame.
    [[nodiscard]] SplatOrders3D::Sorts getSorts(graphics::FrameComposer& composer, core::JobSystem& jobs);

    // Draws the splats of the order with the matrix and the tint of its instance in the pass that runs, and returns whether it did, `false` while the programs of the sort or the pipeline of the draw still compile.
    [[nodiscard]] bool draw(const SplatOrders3D::Entry& entry, const math::Mat4& model, math::Color tint, const Look& look, Part part, const Target& target);

    // Lays the layer over the view in the pass that runs, whose depth attachment has the format that the layer names.
    void lay(graphics::PipelineWaits& waits, const Layer& layer);

  private:
    static constexpr int kQuads = 128;
    static constexpr int kDrawBlock = 0;
    static constexpr int kSeenBlock = 1;
    static constexpr int kLightsBlock = 3;
    static constexpr std::size_t kFogStorage = 5;
    static constexpr int kLayBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr std::uint64_t kLayKey = 1ULL << 40U;

    // The uniform block `splat3d_draw`, laid out under the std140 rules.
    struct DrawBlock {
        std::array<std::array<float, 16>, 2> clip{};
        std::array<std::array<float, 4>, 2> eye{};
        std::array<float, 16> world{};
        std::array<float, 16> turn{};
        std::array<float, 4> tint{};
        std::array<float, 4> view{};
        std::array<float, 4> logDepth{};
        std::array<float, 4> space{};
    };

    // The uniform block `splat3d_seen`.
    struct SeenBlock {
        std::array<float, 4> depthNumbers{};
        std::array<float, 4> logDepth{};
        std::array<float, 4> sight{};
    };

    [[nodiscard]] gpu::Device::Pipeline getPipeline(const Look& look, Part part, const Target& target);
    [[nodiscard]] gpu::Device::Pipeline getLayPipeline(const graphics::PipelineWaits& waits, const Layer& layer);
    [[nodiscard]] static DrawBlock makeBlock(const Splats3D& cloud, const math::Mat4& model, math::Color tint, const Look& look);
    [[nodiscard]] static math::Mat4 getTurn(const math::Mat4& model);

    graphics::Device& device;
    graphics::Shader shader;
    bool reversedDepth;
    graphics::Buffer indices;
    SplatOrder3D order;
    std::optional<SplatSorter3D> sorter;
};

} // namespace haylen::graphics3d
