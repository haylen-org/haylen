#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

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

    // Writes every pixel of the destination, an image of `ViewEffect3D::kLightFormat` of the size of the view, and returns true while the result still changes in a view that holds still. A view without the light of its frame before writes no light there.
    bool render(const ViewEffect3D::Surfaces& surfaces, const Settings& settings, gpu::Device::Image destination);

  private:
    // The image of half the size of a view, which keeps its size while the view does.
    struct Half {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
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

    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kHalfSlot = 2;
    static constexpr std::size_t kPreviousSlot = 3;

    [[nodiscard]] const Half& prepareHalf(std::size_t view, int width, int height);

    graphics::Device& device;
    bool indirect = false;
    std::optional<graphics::Shader> shader;
    Denoiser3D denoiser;
    std::optional<Settings> traced;
    std::vector<Half> halves;
};

} // namespace haylen::graphics3d
