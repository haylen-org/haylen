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
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// An effect that a 3D view runs on its light after it drew its surfaces and before its output: an effect of the scene, such as the shafts of light through a dusty air, on the light that the samples of the frame drew before the antialiasing gathers it, or an effect of the lens, such as the glow of bright light or the flares of a lens, on the light that the antialiasing returns. Views run the effects that the `post.effects` of their camera name under the names they took with `Renderer3D::addPostEffect`, the built-in ones the same way as those of plugins, those of the scene first and then those of the lens, each in the order the camera names them and on the light that the one before returned. A camera may give each effect settings of its own, a value of the options type that the effect declares, which the effect draws the views of that camera with in place of its own options. The automatic exposure of a view measures its light after the effects of the scene and before those of the lens, so a glow does not darken the view. Every method runs on the frame thread.
class PostEffect3D {
  public:
    using Support = ViewEffect3D::Support;

    // Where an effect runs: on the light of the scene before the antialiasing, which gathers what the effect adds over the jitter of its frames as it gathers the surfaces, as light that the air of the scene scatters needs, on the light that the antialiasing returns, as the effects of the lens do, on the colors of the display after the tone mapping and the grading, linear values of the color space of the output from 0 to 1, or above 1 for an output of linear colors, as a vignette or scanlines of a screen want, or on the colors that the view writes into its destination, encoded as the destination keeps them, as a dither or a palette of a screen want. The effects of the display and the output run at the size of the area of the view, on images of half floats without a compression or an exposure. An effect of the scene answers `settling` in every frame whose light it changes in a view that holds still, such as after a change of its options, so the antialiasing gathers its frames again.
    enum class Stage : std::uint8_t {
        Scene,
        Lens,
        Display,
        Output,
    };

    // What an effect reads of a view beyond its light, from the G-buffer of the view: the depth of its surfaces, such as to tell where a light hides behind a surface, their normals and roughness, such as to draw their outlines, and the motion of each pixel since the frame before, such as to blur what moves. An effect that adds light where no surface lies, such as a glow, asks for `added`, so a view whose camera clears only its depth keeps the added light of `Frame::additive` for what lies behind it. An effect that fills the view with the light around the camera, such as that of the water it stands in, asks for `probeLight`.
    struct Needs {
        bool depth = false;
        bool normals = false;
        bool motion = false;
        bool added = false;
        bool probeLight = false;
    };

    // What an effect reads of a view: the devices it draws with, the shader packages of 3D of the app, the camera, which holds every setting of the view, the name the effect took with `Renderer3D::addPostEffect`, the settings that the camera gives it, empty when it gives none, the tier of the renderer, the slot of the view, which keeps its number while the view draws in later frames, so an effect keeps its own images for each slot, the count of the frames that the slot drew before this one, from 0 in its first frame, the size of the light of each eye in pixels, which is the size of the area for an effect of the display or the output and for an effect of the lens of a view whose antialiasing upscales, and the size of the view for every other one, the pixels of that light in a point of the screen, so a pattern keeps its size on screens of any density, the format of its light and whether that light is compressed as x / (1 + x), as in a view of 8 bits, the exposure that the light holds, the image of the light, one sample of light times the exposure in each pixel, premultiplied by its alpha, and an image of the same size and format that the effect may write its result into. A view whose camera clears only its depth and draws blended surfaces or runs an effect that asks for `added` holds in `additive` the light that those surfaces and effects add to what lies behind the view, premultiplied as the light is and already part of it, with `additiveOutput` for its result, and both are empty in every other view. The output lays the light that the surfaces of the view cover over what lies behind it and adds the added light where they do not cover it, so an effect treats `additive` as it treats the light: an effect that moves or blurs the light does the same to it, and an effect that adds light, such as a glow, adds the same light to it. The eyes of the view hold one eye for a view of one eye and two for a view of two eyes, whose images, the light, the output, the added light and the G-buffer alike, are arrays of two layers, one for each eye, which the effect draws in passes of two views. The matrices of each eye place points of the world on its light, with the jitter of the frame for an effect of the scene and without it for an effect of the lens, whose light the antialiasing gathered around the middle of each pixel, and the numbers of its `reconstruction` turn a depth of its depth image into a distance along the eye, the lights of its world are those that its effects may draw from, with the illuminance that the ambient light of its environment gives a surface that faces up, in linear light without the exposure. A view whose camera stands among grids of light probes holds in `probeLight`, for an effect that asked for it, one pixel with their light at the middle of its near plane on the same surface and, in its alpha, the share of the ambient light that they leave, and every other view holds an empty texture there. Where the effect asked for them, the images of the G-buffer hold the depth of the surfaces with the depth it holds where no surface drew, their normals and roughness as `ViewEffect3D` describes them, and the motion of each pixel in pixels, current minus previous, without the jitter of either frame. Those images have the size of the view, which the first two numbers of `reconstruction.size` hold, and their pixels count pixels of the view. `history` is false in the first frame of a slot, after the light changed its size and after a cut of its camera, `stillFrames` counts the frames in a row that drew the same camera, instances, surfaces and lights, and `seconds` is the time since the frame before, which an effect that follows time by its own steps adds up. The tile places the light in the image it is a part of, in the pixels of that light, as each tile of a capture does, where the frame counts the frames of the tile so every tile draws the same sequence of noise and jitter. `reducedMotion` is true while the person asked the system for less motion, which an effect that blurs or animates the image follows by holding still or leaving the light as it is. The parameters are those of the scene, which `Renderer3D::setParameters` sets, while the camera holds those of the view.
    struct Frame {
        graphics::Device& device;
        graphics::FrameComposer& composer;
        const Shaders3D& shaders;
        const Camera3D& camera;
        std::string_view name;
        const PostSettings3D& settings;
        Tier3D tier = Tier3D::Modern;
        std::size_t view = 0;
        std::uint64_t frame = 0;
        int width = 1;
        int height = 1;
        float pixelsPerPoint = 1.0F;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        bool compresses = false;
        float exposure = 1.0F;
        gpu::Device::Image light{};
        gpu::Device::Image output{};
        gpu::Device::Image additive{};
        gpu::Device::Image additiveOutput{};
        std::span<const ViewEffect3D::Eye> eyes;
        std::span<const lighting3d::Light3D> lights;
        math::Vec3 skyIlluminance{};
        graphics::Texture probeLight{};
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        gpu::Device::Image normals{};
        gpu::Device::Image motion{};
        bool history = false;
        std::uint64_t stillFrames = 0;
        float seconds = 0.0F;
        ViewTile3D tile{};
        bool reducedMotion = false;
        const Parameters3D& parameters;
    };

    // The image that holds the light of the view after the effect, the output of the frame or an image of the effect that stays as it is until the effect runs again for the slot, the image that holds the added light after the effect in a view that has it, and whether the light still changes in a view that holds still, so an app that redraws on change keeps drawing.
    struct Result {
        gpu::Device::Image light{};
        gpu::Device::Image additive{};
        bool settling = false;
    };

    PostEffect3D() = default;
    PostEffect3D(const PostEffect3D&) = delete;
    PostEffect3D& operator=(const PostEffect3D&) = delete;
    virtual ~PostEffect3D() = default;

    // How the effect runs on a device of the tier with the capabilities, which the renderer logs once when the effect does not run as itself, and what it reads of a view there.
    [[nodiscard]] virtual Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;
    [[nodiscard]] virtual Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const = 0;
    [[nodiscard]] virtual Stage getStage() const noexcept = 0;

    // Throws `std::invalid_argument` for settings that a camera may not give the effect: settings of another type than the options of the effect, or values that its options refuse. The renderer checks the settings of every effect that a camera names when a view of the camera starts.
    virtual void checkSettings(const PostSettings3D& settings) const = 0;

    // Whether the effect changes the image with the settings of its camera, which a glow of intensity 0 does not. A view on the screen leaves out an effect that changes nothing, with every image and pass that it asks for, so an app keeps the effect named and moves its strength from 0. A view that nobody saw yet still draws it, so its programs compile before the effect first shows.
    [[nodiscard]] virtual bool changesView(const PostSettings3D&) const {
        return true;
    }

    // Draws the effect on the light of the view and returns the image that holds the result.
    virtual Result render(const Frame& frame) = 0;

    // The sentences that say how the effect draws in the tiles of a capture with the settings of its camera, where it reads at most `reach` pixels away from a pixel, such as a reach that it cuts there, or none where it draws there as it draws a whole view.
    [[nodiscard]] virtual std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const = 0;

  protected:
    // Checks settings that hold options of the type with their `check`, and lets empty settings pass.
    template <typename Options> static void checkOptions(const PostSettings3D& settings) {
        if (!settings.empty()) {
            settings.get<Options>().check();
        }
    }

    // The options that the settings of a camera hold, or the options of the effect when the camera gives none.
    template <typename Options> [[nodiscard]] static const Options& pickOptions(const PostSettings3D& settings, const Options& own) {
        return settings.empty() ? own : settings.get<Options>();
    }
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::PostEffect3D::Stage> : EnumTable<haylen::graphics3d::PostEffect3D::Stage> {
    static constexpr std::array<Entry, 4> kNames{{{"scene", Value::Scene}, {"lens", Value::Lens}, {"display", Value::Display}, {"output", Value::Output}}};
};

} // namespace haylen::core
