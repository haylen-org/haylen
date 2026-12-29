#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Parameters3D;

// An effect of the screen that a 3D view runs on its surfaces before they light themselves, such as ambient occlusion, contact shadows or reflections. A view whose camera names effects first draws its opaque and masked surfaces into a thin G-buffer of one sample, a depth image and an image of their normals and roughness, with the motion of each pixel since the frame before where an effect asks for it, and then runs each effect it names, in the order it names them, through the passes of the frame composer. An effect writes the images of the light of the screen that it declares: channels of the occlusion image, whose red channel holds the share of the light of the sky that reaches each pixel and whose green, blue and alpha channels the shadows of the first three lights of the view that ask for contact shadows, the image of reflections and the image of indirect light, which the lit surfaces of the view then read. Effects reach a view by the name they take with `Renderer3D::addEffect`, the built-in ones the same way as those of plugins. Every method runs on the frame thread.
class ViewEffect3D {
  public:
    // The numbers that turn a pixel of the view and a depth of its depth image into a point in the space of the camera, and a point back into a pixel, which `haylen/3d/view3d.glsl` of the shader library reads as four rows of four numbers: the size of the view in pixels and, in its fourth number, 1 for logarithmic depth, the scales of the projection along x and y and its shifts by depth, its offsets along x and y and the two numbers that give the w of clip space from a depth, and the numbers that turn a depth of the depth image into a distance along the camera.
    struct Reconstruction {
        std::array<float, 4> size{};
        std::array<float, 4> projection{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
    };

    // The matrices of one eye of a view and the numbers that place its pixels. A view of one eye holds one, and a view of two eyes, which a pass of two views draws at once, holds the eye of each layer of its images in their order.
    struct Eye {
        math::Mat4 viewMatrix;
        math::Mat4 projection;
        Reconstruction reconstruction;
    };

    // Whether an effect runs on a device as the effect it is, runs another way that the device allows, or cannot run there at all, which leaves its images to the effects around it, with the sentence that says why for the last two.
    struct Support {
        enum class State : std::uint8_t {
            Supported,
            Fallback,
            Unsupported,
        };

        State state = State::Supported;
        std::string reason;
    };

    // What an effect reads of a view beyond its depth and normals: the motion of each pixel since the frame before, with the depth image of that frame, the light that the view drew in the frame before, and the volume of voxels around its camera with the light of the world, whose smallest voxels take the size in meters, or 0 for no volume, and whose middle lies so many meters in front of the camera. The effects of a view share one volume, that of the smallest voxels that one of them asks for, and of two sizes alike the one that lies closer to the camera.
    struct Needs {
        bool motion = false;
        bool previousLight = false;
        float voxelSize = 0.0F;
        float voxelCenterDistance = 0.0F;
    };

    // The images of the light of the screen that an effect writes: the channels of the occlusion image, the image of reflections and the image of indirect light.
    struct Outputs {
        gpu::Device::ColorMask occlusion = gpu::Device::ColorMask::None;
        bool reflections = false;
        bool indirect = false;
    };

    // A light of the view that asks for contact shadows: the direction its light travels for a directional light, or its position for a point or spot light, in the space of the camera, its range, and the channel of the occlusion image that its shadows take, 1 for green, 2 for blue and 3 for alpha.
    struct ContactLight {
        math::Vec3 direction;
        math::Vec3 position;
        bool positional = false;
        float range = 0.0F;
        int channel = 1;
    };

    // The volume of voxels around the camera of a view, whose levels hold the light that the surfaces of the world send out, as the block `haylen_voxels3d` of `haylen/3d/voxels3d.glsl` reads it: the images of each level with their sampler, and the numbers of the uniform block `haylen_voxels`, which goes into the slot `kBlockSlot`. Its places count from the origin of the world.
    struct Voxels {
        static constexpr std::size_t kLevels = 4;
        static constexpr int kBlockSlot = 2;
        static constexpr std::size_t kLightSlot = 4;
        static constexpr std::size_t kSurfacesSlot = 8;
        static constexpr std::size_t kNormalsSlot = 12;
        static constexpr std::size_t kSamplerSlot = 4;

        struct Block {
            std::array<float, 4> counts{};
            std::array<std::array<float, 4>, kLevels> places{};
            std::array<std::array<float, 4>, kLevels> lowest{};
            std::array<std::array<float, 4>, kLevels> highest{};
        };

        std::array<gpu::Device::Image, kLevels> light{};
        std::array<gpu::Device::Image, kLevels> surfaces{};
        std::array<gpu::Device::Image, kLevels> normals{};
        gpu::Device::Sampler sampler{};
        Block block{};

        // Puts the images and the sampler into the slots that the block of the shader library names.
        template <typename Bindings> void bind(Bindings& bindings) const noexcept {
            std::ranges::copy(light, bindings.textures.begin() + kLightSlot);
            std::ranges::copy(surfaces, bindings.textures.begin() + kSurfacesSlot);
            std::ranges::copy(normals, bindings.textures.begin() + kNormalsSlot);
            bindings.samplers[kSamplerSlot] = sampler;
        }
    };

    // What an effect reads of a view: the devices it draws with, the shader packages of 3D of the app, the camera, the tier of the renderer, the slot of the view, which keeps its number while the view draws in later frames, so an effect keeps its own images for each slot, the count of the frames that the slot drew before this one, from 0 in its first frame, which its noise follows, and of those in a row that drew the same camera, instances, surfaces and lights, the size of each eye of the view in pixels, the matrices and the numbers that place the pixels of each eye, one eye for a view of one eye and two for a view of two eyes, whose images are arrays of two layers, one for each eye, which the effect draws in passes of two views, the depth image of its G-buffer with the depth it holds where no surface drew and the image of normals and roughness, and the images of the light of the screen. Where the effect asked for them, the motion image holds in each pixel the distance in pixels it moved since the frame before, current minus previous, in its red and green channels and its distance along the camera in that frame in its blue one, and the view holds its depth image, the matrices and the numbers of each eye of that frame and the light it drew, without exposure, which `history` says hold that frame of the same view. The volume of voxels stands where an effect asked for one and it holds enough light to show, and is null otherwise, such as in a world without surfaces. The outputs in `written` are those that the effects before this one wrote in this frame, whose light an effect may keep by drawing over or under it, while an image that none of them wrote holds nothing of this frame. The lights that ask for contact shadows come in the order of their channels. The pixels of the view in a point of the screen keep a pattern at one size on every density. The tile places the view in the image it draws a part of, as each tile of a capture does, where the frame counts the frames of the tile so every tile draws the same sequence of noise and jitter. The parameters are those of the scene, while the camera holds its own.
    struct Surfaces {
        graphics::Device& device;
        graphics::FrameComposer& composer;
        const Shaders3D& shaders;
        const Camera3D& camera;
        Tier3D tier = Tier3D::Modern;
        std::size_t view = 0;
        std::uint64_t frame = 0;
        std::uint64_t stillFrames = 0;
        int width = 1;
        int height = 1;
        std::span<const Eye> eyes;
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        gpu::Device::Image normals{};
        gpu::Device::Image motion{};
        bool history = false;
        gpu::Device::Image previousDepth{};
        std::span<const Eye> previousEyes;
        gpu::Device::Image previousLight{};
        const Voxels* voxels = nullptr;
        gpu::Device::Image occlusion{};
        gpu::Device::Image reflections{};
        gpu::Device::Image indirect{};
        Outputs written{};
        std::span<const ContactLight> contactLights;
        float pixelsPerPoint = 1.0F;
        ViewTile3D tile{};
        const Parameters3D& parameters;

        // How a pass that writes some channels of the occlusion image opens it: it keeps what the effects before it wrote, and the first one starts every channel at full light, since the image holds nothing of this frame and a view reads all of its channels.
        [[nodiscard]] gpu::Device::ColorAttachment openOcclusion() const noexcept {
            const bool first = written.occlusion == gpu::Device::ColorMask::None;
            return {.image = occlusion, .load = first ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = math::Color::white()};
        }
    };

    // The formats of the image of normals and roughness, with the world normal folded onto an octahedron in its red and green channels, the roughness in its blue one and the identity of the instance in its alpha, one of 254 bytes that tells it from the instances around it, or 1 for a raw shader, which writes none, of the motion image, of the occlusion image and of the images of reflections and indirect light, which hold light without exposure in their red, green and blue channels, premultiplied by the share in their alpha that replaces the light of the sky. Every effect writes them that way, reflections as radiance and indirect light as illuminance, since the effects that share an image blend their light over or under each other by that share, so a pixel without a share holds no light.
    static constexpr gpu::Device::PixelFormat kNormalsFormat = gpu::Device::PixelFormat::Rgba8;
    static constexpr gpu::Device::PixelFormat kMotionFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr gpu::Device::PixelFormat kOcclusionFormat = gpu::Device::PixelFormat::Rgba8;
    static constexpr gpu::Device::PixelFormat kLightFormat = gpu::Device::PixelFormat::Rgba16Float;

    // The frames after which the noise of every effect of the screen, the jitter of every antialiasing and the noise of hashed alpha repeat, which an effect turns its noise by as `frame % kNoiseFrames`. A view that holds still gathers that many frames, which hold every pattern of the noise once, and then keeps its image while it holds still.
    static constexpr std::uint64_t kNoiseFrames = 64;

    ViewEffect3D() = default;
    ViewEffect3D(const ViewEffect3D&) = delete;
    ViewEffect3D& operator=(const ViewEffect3D&) = delete;
    virtual ~ViewEffect3D() = default;

    // How the effect runs on a device of the tier with the capabilities, which the renderer logs once when the effect does not run as itself, what it reads of a view there and the images it writes there.
    [[nodiscard]] virtual Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;
    [[nodiscard]] virtual Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;
    [[nodiscard]] virtual Outputs getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;

    // Draws the effect on the surfaces of the view into every pixel of the images it declares, and returns true while its images still change in a view that holds still, such as while its history gathers samples, so an app that redraws on change keeps drawing.
    virtual bool render(const Surfaces& surfaces) = 0;

    // The sentences that say how the effect draws in the tiles of a capture, where it reads at most `reach` pixels away from a pixel, such as a reach that it cuts there, or none where it draws there as it draws a whole view.
    [[nodiscard]] virtual std::vector<std::string> getTileChanges(int reach) const = 0;

    // Whether the effect changes the image with its options, which an occlusion of intensity 0 does not. A view on the screen leaves out an effect that changes nothing, with the G-buffer and the passes that it asks for, while a view that nobody saw yet still draws it, so its programs compile before the effect first shows.
    [[nodiscard]] virtual bool changesView() const {
        return true;
    }
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ViewEffect3D::Support::State> : EnumTable<haylen::graphics3d::ViewEffect3D::Support::State> {
    static constexpr std::array<Entry, 3> kNames{{{"supported", Value::Supported}, {"fallback", Value::Fallback}, {"unsupported", Value::Unsupported}}};
};

} // namespace haylen::core
