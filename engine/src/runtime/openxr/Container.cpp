#include "runtime/openxr/Container.hpp"

#include <cstdint>
#include <utility>

namespace haylen::platform::openxr {

bool Container::isOffered(const Instance& instance, XrSystemId system) {
    if (!instance.hasExtension(XR_EXT_SPATIAL_CONTAINER_EXTENSION_NAME) || !instance.hasExtension(XR_EXT_SPATIAL_CONTAINER_SELF_RENDERING_EXTENSION_NAME)) {
        return false;
    }

    XrSystemSpatialContainerPropertiesEXT containers{.type = XR_TYPE_SYSTEM_SPATIAL_CONTAINER_PROPERTIES_EXT, .next = nullptr, .maxSpatialContainerCount = 0, .supportsBounded = XR_FALSE, .supportsImmersive = XR_FALSE};
    XrSystemProperties properties{.type = XR_TYPE_SYSTEM_PROPERTIES, .next = &containers, .systemId = XR_NULL_SYSTEM_ID, .vendorId = 0, .systemName = {}, .graphicsProperties = {}, .trackingProperties = {}};
    gpu::openxr::Results::check(xrGetSystemProperties(instance.get(), system, &properties), "describe its headset");
    return containers.supportsImmersive == XR_TRUE && containers.maxSpatialContainerCount > 0;
}

// A new container is hidden and bounded, and the runtime honors a mode that the app asks for a hidden container, so the container shows immersive from its first frame.
Container::Container(const Instance& instance, XrSession owner, XrViewConfigurationType views) : session(owner), configuration(views) {
    instance.findFunction("xrCreateSpatialContainerEXT", createContainer, "find the functions of its spatial containers");
    instance.findFunction("xrDestroySpatialContainerEXT", destroyContainer, "find the functions of its spatial containers");
    instance.findFunction("xrRequestSpatialContainerVisibleEXT", requestVisible, "find the functions of its spatial containers");
    instance.findFunction("xrRequestSpatialContainerBoundsModeEXT", requestBoundsMode, "find the functions of its spatial containers");
    instance.findFunction("xrBeginSpatialContainerRenderingEXT", beginRendering, "find the functions of its spatial containers");
    instance.findFunction("xrEndSpatialContainerRenderingEXT", endRendering, "find the functions of its spatial containers");
    instance.findFunction("xrLocateSpatialContainerViewsEXT", locateViews, "find the functions of its spatial containers");

    const XrSpatialContainerCreateInfoEXT info{.type = XR_TYPE_SPATIAL_CONTAINER_CREATE_INFO_EXT, .next = nullptr, .graphicsPresentation = XR_SPATIAL_CONTAINER_GRAPHICS_PRESENTATION_SELF_RENDERING_EXT, .suggestedBounds = {.width = 0.0F, .height = 0.0F, .depth = 0.0F}};
    gpu::openxr::Results::check(createContainer(session, &info, &container), "make the spatial container of the session");
    layer.spatialContainer = container;
    projection.viewConfigurationType = configuration;

    const XrSpatialContainerBoundsModeRequestInfoEXT immersive{.type = XR_TYPE_SPATIAL_CONTAINER_BOUNDS_MODE_REQUEST_INFO_EXT, .next = nullptr, .boundsMode = XR_SPATIAL_CONTAINER_BOUNDS_MODE_IMMERSIVE_EXT};
    gpu::openxr::Results::check(requestBoundsMode(container, &immersive), "make the spatial container of the session immersive");
    const XrSpatialContainerVisibleRequestInfoEXT visible{.type = XR_TYPE_SPATIAL_CONTAINER_VISIBLE_REQUEST_INFO_EXT, .next = nullptr, .visible = XR_TRUE};
    gpu::openxr::Results::check(requestVisible(container, &visible), "show the spatial container of the session");
}

// The runtime ends the frames of a container that it destroys.
Container::~Container() {
    destroyContainer(container);
}

void Container::begin() {
    if (rendering) {
        return;
    }

    const XrSpatialContainerBeginInfoEXT info{.type = XR_TYPE_SPATIAL_CONTAINER_BEGIN_INFO_EXT, .next = nullptr, .spatialContainer = container, .primaryViewConfigurationType = configuration};
    gpu::openxr::Results::check(beginRendering(session, &info), "start the frames of the spatial container of the session");
    rendering = true;
}

void Container::end() {
    if (!std::exchange(rendering, false)) {
        return;
    }

    const XrSpatialContainerEndInfoEXT info{.type = XR_TYPE_SPATIAL_CONTAINER_END_INFO_EXT, .next = nullptr, .spatialContainer = container};
    gpu::openxr::Results::check(endRendering(session, &info), "end the frames of the spatial container of the session");
}

void Container::hide() {
    const XrSpatialContainerVisibleRequestInfoEXT hidden{.type = XR_TYPE_SPATIAL_CONTAINER_VISIBLE_REQUEST_INFO_EXT, .next = nullptr, .visible = XR_FALSE};
    gpu::openxr::Results::check(requestVisible(container, &hidden), "hide the spatial container of the session");
}

// A runtime that shows the container far away may draw it with fewer views, which it then repeats, so the views of the engine always come in the number of the configuration.
bool Container::locate(XrTime time, XrSpace space, std::span<XrView> views) {
    const XrSpatialContainerViewLocateInfoEXT target{.type = XR_TYPE_SPATIAL_CONTAINER_VIEW_LOCATE_INFO_EXT, .next = nullptr, .viewConfigurationType = configuration, .space = space, .spatialContainer = container};
    const XrSpatialContainerViewsLocateInfoEXT info{.type = XR_TYPE_SPATIAL_CONTAINER_VIEWS_LOCATE_INFO_EXT, .next = nullptr, .displayTime = time, .viewLocateInfoCount = 1, .viewLocateInfos = &target};
    XrSpatialContainerViewStateEXT state{.type = XR_TYPE_SPATIAL_CONTAINER_VIEW_STATE_EXT, .next = nullptr, .viewStateFlags = 0, .viewConfigurationType = configuration, .shouldSubmitLayers = XR_FALSE, .recommendedImageExtent = {.width = 0, .height = 0}};
    gpu::openxr::Results::check(locateViews(session, &info, 1, &state, static_cast<std::uint32_t>(views.size()), views.data()), "locate the eyes in the spatial container of the session");
    const bool located = (state.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) != 0;
    return state.shouldSubmitLayers == XR_TRUE && located;
}

// A frame without layers keeps what the container showed, since the runtime asked for none or the head was lost.
const void* Container::describeFrame(std::span<const XrCompositionLayerBaseHeader* const> layers) {
    layer.retainPreviousSubmission = layers.empty() ? XR_TRUE : XR_FALSE;
    layer.layerCount = static_cast<std::uint32_t>(layers.size());
    layer.layers = layers.empty() ? nullptr : layers.data();
    return &frame;
}

} // namespace haylen::platform::openxr
