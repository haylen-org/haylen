#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

class Session;

// A composition layer of an XR session: a quad, a section of a cylinder, a section of a sphere with an equirectangular image or a cube infinitely far, placed in a space of the session, whose image the app draws into and which shows over the views of the session, over the layers added before it and without the depth of the world. A runtime that composes layers, such as WebXR with its layers or OpenXR, samples the image once on its way to the lenses, so text and video on a layer stay sharper than in the views, while the 3D renderer draws the layers of every other runtime into the views itself as unlit surfaces, in the same order and places. The layer ends when the app removes it, when its owner ends or when its session ends.
class Layer final {
  public:
    using Kind = SessionClient::LayerKind;
    using Layout = SessionClient::LayerLayout;
    using Shape = SessionClient::LayerShape;

    // The faces of a cube, in the order positive x, negative x, positive y, negative y, positive z and negative z.
    static constexpr std::size_t kFaces = 6;

    // The most layers of one session, as the runtimes of headsets compose them.
    static constexpr std::size_t kMaxLayers = 16;

    ~Layer() = default;

    Layer(const Layer&) = delete;
    Layer& operator=(const Layer&) = delete;

    [[nodiscard]] const Shape& getShape() const noexcept {
        return shape;
    }

    // Moves the layer or changes the size of its shape from the next frame on. Throws `std::invalid_argument` for a shape that `check` refuses or that changes the kind, the layout, the space or the size of the image of the layer, and `std::logic_error` for a layer that was removed.
    void setShape(const Shape& value);

    // Whether the runtime of the session composes the layer, and otherwise the 3D renderer draws it into the views of the session.
    [[nodiscard]] bool isComposed() const noexcept {
        return composed;
    }

    // The image that the app draws the layer into in the frame that the app updates, of the pixel size of its shape, which the app draws again in every frame that the person sees while the runtime composes the layer, since the runtime may hand out another image in each frame. Throws `std::logic_error` for a cube, which has six faces, and the target is invalid while the person sees nothing of the frame of a composed layer and once the layer was removed.
    [[nodiscard]] const graphics::RenderTarget& getTarget() const;

    // The image of a face of a cube, in the order of `kFaces`. Throws `std::logic_error` for a layer that is no cube and `std::out_of_range` for a face past the sixth.
    [[nodiscard]] const graphics::RenderTarget& getFaceTarget(std::size_t face) const;

    [[nodiscard]] bool isRemoved() const noexcept {
        return session == nullptr;
    }

    // Removes the layer from its session, which shows it no more from the next frame on. Removing it again changes nothing.
    void remove() noexcept;

    // The shape of a layer of the kind in the space of which the app names nothing else: at the origin of the space, unturned, a quad of 1 by 1 meters, a cylinder of a radius of 2 meters over an eighth of a turn twice as wide as it is high, an equirect infinitely far around the whole turn from straight down to straight up, and an image of 1024 by 1024 pixels in the layout `mono`.
    [[nodiscard]] static Shape getDefaultShape(Kind kind, SessionClient::Space space) noexcept;

    // Throws `std::invalid_argument` for a shape whose sizes, angles, pose or pixel size cannot show, such as a quad without an area, a cylinder or an equirect that spans more than a turn, a cube that is not square or that takes a stereo layout, or a stereo layout of an odd width.
    static void check(const Shape& value);

  private:
    friend class Session;

    // The shape with angles of at most the exact turn, which `6.2832` rounds up past, as the runtime takes it.
    [[nodiscard]] static Shape toExact(Shape value) noexcept;

    Layer(Session& parent, const Shape& value, core::Lifetime holder) : shape(value), session(&parent), owner(std::move(holder)) {}

    [[nodiscard]] std::size_t getImageCount() const noexcept {
        return shape.kind == Kind::Cube ? kFaces : 1;
    }

    Shape shape;
    Session* session;
    core::Lifetime owner;
    std::uint64_t id = 0;
    bool composed = false;
    std::array<graphics::RenderTarget, kFaces> targets{};
};

} // namespace haylen::xr
