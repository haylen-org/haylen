#pragma once

#include <openxr/openxr.h>

#include <span>

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The spatial container that shows an immersive session of an app that the headset started as a panel, through `XR_EXT_spatial_container` and `XR_EXT_spatial_container_self_rendering`. A session with a container never moves through the states of a session: the container shows, takes the input of the person and closes instead, and the views of each frame and the layers that the frame shows belong to the container.
class Container final {
  public:
    // Whether the runtime shows immersive containers on the headset of the system.
    [[nodiscard]] static bool isOffered(const Instance& instance, XrSystemId system);

    // Makes the container of the session and asks the runtime to show it immersive, which the runtime tells through its events once it shows.
    Container(const Instance& instance, XrSession owner, XrViewConfigurationType views);
    ~Container();

    Container(const Container&) = delete;
    Container& operator=(const Container&) = delete;

    [[nodiscard]] XrSpatialContainerEXT get() const noexcept {
        return container;
    }

    [[nodiscard]] bool isRendering() const noexcept {
        return rendering;
    }

    // Starts the frames of the container once it shows, outside a frame of the runtime.
    void begin();

    // Ends the frames of the container once it hid or closed.
    void end();

    // Asks the runtime to hide the container, which ends the session once the runtime tells that it hid.
    void hide();

    // Locates the views of the frame in the space, and answers whether the runtime wants the layers of the container in this frame.
    [[nodiscard]] bool locate(XrTime time, XrSpace space, std::span<XrView> views);

    // The struct that a projection layer of the container chains, which names the views that drew it.
    [[nodiscard]] const void* describeProjection() const noexcept {
        return &projection;
    }

    // The struct that the end of a frame chains, which hands the layers to the container, or keeps the layers of the frame before when there are none.
    [[nodiscard]] const void* describeFrame(std::span<const XrCompositionLayerBaseHeader* const> layers);

  private:
    template <typename T> void find(const Instance& instance, const char* name, T& function) {
        gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), name, reinterpret_cast<PFN_xrVoidFunction*>(&function)), "find the functions of its spatial containers");
    }

    XrSession session;
    XrViewConfigurationType configuration;
    XrSpatialContainerEXT container = XR_NULL_HANDLE;
    bool rendering = false;
    PFN_xrCreateSpatialContainerEXT createContainer = nullptr;
    PFN_xrDestroySpatialContainerEXT destroyContainer = nullptr;
    PFN_xrRequestSpatialContainerVisibleEXT requestVisible = nullptr;
    PFN_xrRequestSpatialContainerBoundsModeEXT requestBoundsMode = nullptr;
    PFN_xrBeginSpatialContainerRenderingEXT beginRendering = nullptr;
    PFN_xrEndSpatialContainerRenderingEXT endRendering = nullptr;
    PFN_xrLocateSpatialContainerViewsEXT locateViews = nullptr;
    XrSpatialContainerCompositionLayerViewConfigurationEXT projection{.type = XR_TYPE_SPATIAL_CONTAINER_COMPOSITION_LAYER_VIEW_CONFIGURATION_EXT, .next = nullptr, .viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO};
    XrSpatialContainerLayerEXT layer{.type = XR_TYPE_SPATIAL_CONTAINER_LAYER_EXT, .next = nullptr, .spatialContainer = XR_NULL_HANDLE, .retainPreviousSubmission = XR_FALSE, .layerCount = 0, .layers = nullptr};
    XrSpatialContainerLayerFrameEndInfoEXT frame{.type = XR_TYPE_SPATIAL_CONTAINER_LAYER_FRAME_END_INFO_EXT, .next = nullptr, .containerLayerCount = 1, .containerLayers = &layer};
};

} // namespace haylen::platform::openxr
