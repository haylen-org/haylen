#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class KeptImages3D;

// The images of its own that an effect, an effect of the lens or an antialiasing draws into for the view that it runs on, which the frame of the view hands it. The effect asks for each one in every frame that uses it, by a name that is a constant of the effect, and the renderer keeps it for the view from frame to frame. An image that the effect stopped asking for, such as once the camera names the effect no more, leaves after `kKeptFrames` frames of the view, and all of them leave with the view, so an effect holds no image of a view itself.
class EffectImages3D final {
  public:
    // The frames of a view, about a second, that it keeps an image that nothing asked for, so an effect that comes back soon goes on with it.
    static constexpr std::uint64_t kKeptFrames = 60;

    // What asks for an image, so an effect of the screen, an effect of the lens and an antialiasing of one name keep their own.
    enum class Kind : std::uint8_t {
        ViewEffect,
        PostEffect,
        Antialiasing,
    };

    // Whose images a view hands out: the kind and the name of the effect, its place among the effects of that name in the camera, and whether the view goes on from the frame before.
    struct Owner {
        Kind kind = Kind::ViewEffect;
        std::string_view name{};
        std::size_t place = 0;
        bool continues = false;
    };

    // The size of an image in pixels, its layers, one for each eye of the view, and its format.
    struct Shape {
        int width = 1;
        int height = 1;
        int eyes = 1;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;

        friend bool operator==(const Shape&, const Shape&) = default;
    };

    // An image to draw into, and whether it holds what the effect drew into it in the frame before of the view, which an image that is new or of another shape, a cut of the camera and a frame without the effect take from it.
    struct Image {
        gpu::Device::Image image{};
        bool filled = false;
    };

    // Two images that take turns from frame to frame, as a history needs them: the one to draw into, the one that the frame before of the view drew into, and whether that one holds what the effect drew there.
    struct Turns {
        gpu::Device::Image current{};
        gpu::Device::Image previous{};
        bool filled = false;
    };

    EffectImages3D(graphics::Device& graphics, KeptImages3D& images, const Owner& asking) noexcept : device(&graphics), kept(&images), owner(asking) {}

    // The image of a name in this frame. A request for the same name in the same frame returns the same image, and one with another shape or through the other function throws `std::invalid_argument`. A shape that changed since the frame before makes a new image.
    [[nodiscard]] Image get(std::string_view name, const Shape& shape) const;
    [[nodiscard]] Turns getTurns(std::string_view name, const Shape& shape) const;

    // The image of a pair that the frame before of the view drew into, for an effect that shows it again without drawing, such as in a view that holds still. The pair keeps its turns until the frame calls `getTurns`. An image that does not hold that frame comes back empty.
    [[nodiscard]] Image getLast(std::string_view name, const Shape& shape) const;

  private:
    graphics::Device* device;
    KeptImages3D* kept;
    Owner owner;
};

} // namespace haylen::graphics3d
