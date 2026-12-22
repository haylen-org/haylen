#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <variant>
#include <vector>

#include "gpu/openxr/Binding.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "runtime/openxr/Handle.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The composition layers of a session, each with a swapchain of its own that the runtime draws over the views in the shape of the layer: quads through the core of OpenXR, cylinders through `XR_KHR_composition_layer_cylinder`, equirects through `XR_KHR_composition_layer_equirect2` and cubes through `XR_KHR_composition_layer_cube`. A layer takes an image of its swapchain the first time that the engine asks for it in a frame, and the runtime shows the image that the layer gave back last, so a layer shows nothing until its first image.
class Layers final {
  public:
    // What the layers draw with: the session, the binding of the graphics API of the device, the format of the images and the most layers that the runtime composes in a frame, the views included.
    struct Start {
        XrSession session = XR_NULL_HANDLE;
        gpu::openxr::Binding& binding;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8Srgb;
        std::uint32_t maxLayers = 0;
    };

    Layers(const Instance& owner, const Start& start);

    // Adds a layer in the space that the session found for its shape. Throws `core::ContractError` with `unsupported` for a kind whose extension the runtime lacks or for more layers than the runtime composes, which the engine then draws into the views itself.
    [[nodiscard]] std::uint64_t add(const haylen::xr::SessionClient::LayerShape& shape, XrSpace space);
    void update(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape);
    [[nodiscard]] haylen::xr::SessionClient::Target getTarget(std::uint64_t layer, std::uint32_t face);
    void remove(std::uint64_t layer);

    // Gives the runtime back the images that the frame took, before the frame ends.
    void release();

    // Appends to the layers of the frame every layer that has an image, in the order that the layers were added, which stay valid until the next call.
    void compose(std::vector<const XrCompositionLayerBaseHeader*>& frameLayers);

  private:
    using Composition = std::variant<XrCompositionLayerQuad, XrCompositionLayerCylinderKHR, XrCompositionLayerEquirect2KHR, XrCompositionLayerCubeKHR>;

    // One layer with its swapchain, its images and the image that the frame holds.
    struct Layer {
        std::uint64_t id = 0;
        haylen::xr::SessionClient::LayerShape shape;
        XrSpace space = XR_NULL_HANDLE;
        Handle<XrSwapchain, &xrDestroySwapchain> swapchain;
        std::vector<std::uint64_t> images;
        std::uint32_t acquired = 0;
        bool held = false;
        bool shown = false;
    };

    // The layers of the frame that one layer takes, two for a stereo layout with one for each eye.
    [[nodiscard]] static std::uint32_t countComposed(const haylen::xr::SessionClient::LayerShape& shape) noexcept;
    [[nodiscard]] static Composition describe(const Layer& layer, XrEyeVisibility eye, const XrSwapchainSubImage& image) noexcept;

    void requireKind(haylen::xr::SessionClient::LayerKind kind) const;
    [[nodiscard]] Layer& find(std::uint64_t layer);
    void acquire(Layer& layer);

    const Instance& instance;
    XrSession session;
    gpu::openxr::Binding& binding;
    gpu::Device::PixelFormat format;
    std::uint32_t maxLayers;
    std::vector<Layer> layers;
    std::vector<Composition> composed;
    std::uint64_t nextLayer = 1;
};

} // namespace haylen::platform::openxr
