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
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class ShaderValues;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Parameters3D;

// The passes of a material that runs a shader of an app or a plugin over the image of a 3D view, a post material, an antialiasing material or an effect material: the program of each pass, its images for each slot of a view, the bytes of its values and what its programs declare of the images of the view. The library `haylen/3d/post3d.glsl` gives the shader its first uniform block and the images at its first bindings, and the material binds the images and the blocks that its own library adds.
class MaterialPasses3D final {
  public:
    // How the errors name the material with its article, such as `a post material`, the library that its source includes, the first bindings of the uniform blocks and the textures of its own, and whether its last pass may draw an image smaller than the view.
    struct Kind {
        std::string_view name;
        std::string_view library;
        int firstOwnBlock = 0;
        int firstOwnTexture = 0;
        bool scalesLast = false;
    };

    // An image of the view at its binding, with the filter of its sampler.
    struct ViewImage {
        int slot = 0;
        gpu::Device::Image image{};
        graphics::Texture::Filter filter = graphics::Texture::Filter::Nearest;
    };

    // What the passes draw for: the slot of the view, the size of each eye and the format of the images between the passes, the eyes, the depth where no surface drew, the exposure that the light holds, the pixels of the view in a point of the screen, whether the light is compressed, the place of the view in the image that it draws a part of, and the images of the view and the blocks that the library of the material adds, each bound only where the program of a pass declares it.
    struct Frame {
        graphics::FrameComposer& composer;
        std::size_t view = 0;
        int width = 1;
        int height = 1;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        std::span<const ViewEffect3D::Eye> eyes;
        float farDepth = 1.0F;
        float exposure = 1.0F;
        float pixelsPerPoint = 1.0F;
        bool compresses = false;
        ViewTile3D tile{};
        std::span<const ViewImage> images;
        std::span<const ScreenPass3D::Uniforms> blocks;
    };

    // The image that the last pass draws into, with its size, its format and the channels that it takes, which keeps the others.
    struct Target {
        gpu::Device::Image image{};
        int width = 1;
        int height = 1;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;

        // How a pass that writes some channels finds the others: as they are, or at 1 where nothing wrote the image in this frame.
        gpu::Device::Load load = gpu::Device::Load::Keep;
    };

    // The bindings of `haylen/3d/post3d.glsl`: the image that a pass reads and the image of the view, which the passes bind themselves, and the depth, normals and motion of its G-buffer.
    static constexpr int kImageSlot = 0;
    static constexpr int kLightSlot = 1;
    static constexpr int kDepthSlot = 2;
    static constexpr int kNormalsSlot = 3;
    static constexpr int kMotionSlot = 4;

    // Throws `std::invalid_argument` for a shader or passes that no material runs, as `PostMaterial3D` describes.
    MaterialPasses3D(graphics::Device& device, graphics::Shader shader, std::span<const PostMaterial3D::Pass> passes, const Kind& kind);

    // Whether the program of a pass declares a texture at the slot, read again whenever the shader takes new contents.
    [[nodiscard]] bool declares(int slot);

    // Packs the values and the parameters of the camera and of the scene that the shader reads for the next draws, and returns the digest of the parameters, of the contents of the shader and of those of the textures of the values, which tells whether any of them changed.
    [[nodiscard]] std::uint64_t pack(const graphics::ShaderValues& values, const Parameters3D& ofCamera, const Parameters3D& ofScene);

    // Draws every pass with the values that `pack` packed, from the source into the target.
    void draw(const Frame& frame, const graphics::ShaderValues& values, gpu::Device::Image source, const Target& target, std::string_view label);

  private:
    // The program of a pass, its variant with `stereo` for a view of two eyes, which a source that names its variants may leave out, and the number that divides the size of the view into the size of its image.
    struct Program {
        std::string name;
        std::optional<std::string> stereo;
        int scale = 1;
    };

    // The images that the passes before the last one draw into for one slot of a view, of the size of the view, the format of its light and the count of its eyes that they were made for.
    struct Images {
        std::vector<graphics::GpuObject<gpu::Device::Image>> images;
        std::vector<std::array<int, 2>> sizes;
        int width = 0;
        int height = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        int views = 1;
    };

    // The floats of the block of the library: the size of the image, the four rows of the view, the row of its depth and exposure and the row of its place in the whole image, with the four rows of the view once for each eye in the variant with `stereo`.
    static constexpr std::size_t kLibraryFloats = 28;
    static constexpr std::size_t kStereoLibraryFloats = 44;

    static void checkShader(const graphics::Shader& shader, const Kind& kind);
    static void checkPass(const PostMaterial3D::Pass& pass, bool last, const Kind& kind);

    void addPass(const PostMaterial3D::Pass& pass);
    [[nodiscard]] Images& prepareImages(const Frame& frame, int views);
    [[nodiscard]] const std::string& getProgramName(std::size_t index, int views) const;
    [[nodiscard]] std::span<const float> writeLibrary(const Frame& frame);

    graphics::Device& device;
    graphics::Shader shader;
    std::string material;
    std::vector<Program> programs;
    std::vector<std::byte> bytes;
    std::array<float, kStereoLibraryFloats> library{};
    std::vector<ScreenPass3D::Uniforms> uniforms;
    std::vector<Images> slots;
    std::optional<std::uint32_t> declaredVersion;
    std::vector<int> declared;
};

} // namespace haylen::graphics3d
