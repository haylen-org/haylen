#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Marches the rays of the reflections or of the indirect light of the screen of a view at half its size through its depth, takes the light it drew in the frame before where they meet a surface, denoises that and brings it to the size of the view into an image of the light of the screen.
class ScreenTrace3D final {
  public:
    // The farthest a ray travels and the thickness that a surface takes behind what the view sees, in meters, and the roughness past which a surface reflects only the sky.
    struct Settings {
        float distance = 1.0F;
        float thickness = 0.3F;
        float maxRoughness = 1.0F;

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // Traces the indirect light when it spreads its rays over the hemisphere, and the reflections otherwise.
    ScreenTrace3D(graphics::Device& graphics, bool spreads, const Denoiser3D::Options& denoising);

    void setDenoising(const Denoiser3D::Options& value);

    // Writes every pixel of the destination, an image of `ViewEffect3D::kLightFormat` of the size of the view, over the light that the effects before wrote there, and returns true while the result still changes in a view that holds still. A view without the light of its frame before writes no light there.
    bool render(const ViewEffect3D::Surfaces& surfaces, const Settings& settings, gpu::Device::Image destination);

    // The columns of the matrix that takes a point of the space of the camera of an eye in this frame to the clip space of that eye in the frame before.
    [[nodiscard]] static std::array<std::array<float, 4>, 4> getReprojection(const ViewEffect3D::Eye& eye, const ViewEffect3D::Eye& previous);

  private:
    // The image of half the size of a view, an array of a layer for each eye of a view of two eyes, which keeps its size and count of views while the view does.
    struct Half {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
        int views = 0;
    };

    // The block of the programs, laid out under the std140 rules, whose rows `reflection3d.glsl` describes.
    struct Block {
        ViewEffect3D::Reconstruction reconstruction;
        std::array<float, 4> viewX{};
        std::array<float, 4> viewY{};
        std::array<float, 4> viewZ{};
        std::array<std::array<float, 4>, 4> reproject{};
        std::array<float, 4> settings{};
        std::array<float, 4> halfSize{};
        std::array<float, 4> noise{};
    };

    // The block of the programs for a view of two eyes, laid out under the std140 rules as the variants with `stereo` declare it: the rows of `Block` that each eye has of its own as arrays of two, one for each eye, and then the rows that both eyes share.
    struct StereoBlock {
        std::array<std::array<float, 4>, 2> size{};
        std::array<std::array<float, 4>, 2> projection{};
        std::array<std::array<float, 4>, 2> offsets{};
        std::array<std::array<float, 4>, 2> depth{};
        std::array<std::array<float, 4>, 2> viewX{};
        std::array<std::array<float, 4>, 2> viewY{};
        std::array<std::array<float, 4>, 2> viewZ{};
        std::array<std::array<float, 4>, 2> reprojectX{};
        std::array<std::array<float, 4>, 2> reprojectY{};
        std::array<std::array<float, 4>, 2> reprojectZ{};
        std::array<std::array<float, 4>, 2> reprojectW{};
        std::array<float, 4> settings{};
        std::array<float, 4> halfSize{};
        std::array<float, 4> noise{};
    };

    // The features of the programs in the order of their keys, where the program of the reflections takes none.
    static constexpr std::array<std::string_view, 3> kFeatures{"", "indirect", "upsample"};
    static constexpr std::size_t kReflectionProgram = 0;
    static constexpr std::size_t kIndirectProgram = 1;
    static constexpr std::size_t kUpsampleProgram = 2;
    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kHalfSlot = 2;
    static constexpr std::size_t kPreviousSlot = 3;

    [[nodiscard]] const Half& prepareHalf(std::size_t view, int width, int height, int views);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(std::size_t program, int views, ScreenPass3D::Layering layering = ScreenPass3D::Layering::Replace);
    [[nodiscard]] static StereoBlock makeStereoBlock(const Block& block, std::span<const ViewEffect3D::Eye> eyes, std::span<const ViewEffect3D::Eye> previousEyes);

    graphics::Device& device;
    bool indirect = false;
    std::optional<graphics::Shader> shader;
    Denoiser3D denoiser;
    std::optional<Settings> traced;
    std::vector<Half> halves;
    // The names of the variants of the programs, for one view and for two, which the trace finds the first time a view of that count draws.
    std::array<std::array<std::string, kFeatures.size()>, 2> programs;
};

} // namespace haylen::graphics3d
