#pragma once

#include <openxr/openxr.h>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/openxr/Results.hpp"
#include "runtime/openxr/Handle.hpp"

namespace haylen::platform::openxr {

// The instance of OpenXR of the process, which the loader of OpenXR makes with the active runtime of the system and keeps while the process lives. It enables the extensions that bind the graphics APIs of the build, those of the platform, the optional ones that the engine reads where the runtime offers them and those that the app names in `xr.openXrExtensions` of `haylen.json`.
class Instance final {
  public:
    // What the platform adds to the instance: the extensions that it requires, the start of the loader before its first call and the struct that it chains to the creation of the instance, such as the virtual machine and the activity of Android.
    struct Platform {
        std::vector<std::string> extensions;
        std::function<void()> initializeLoader;
        std::function<const void*()> describe;
        // Whether the system started the app as a panel, beside which its immersive sessions show through a spatial container, such as an app that Android XR starts in a space that the system manages. Platforms whose apps start in their window leave it empty.
        std::function<bool()> startsAsPanel;
    };

    // What the app adds: its name and its build, which the runtime shows, and the extensions of `xr.openXrExtensions`.
    struct App {
        std::string name;
        std::uint32_t build = 0;
        std::vector<std::string> extensions;
    };

    // The extensions of OpenXR that the engine reads where the runtime offers them: the joints of the hands, the refresh rates of the display, the space `localFloor`, the space `unbounded`, the kinds of composition layers besides quads, the anchors of spatial entities and those of spaces, the foveation of the views, the spatial containers that show the sessions of an app that starts as a panel, the models of the controllers, the body and the face.
    static constexpr std::array<std::string_view, 26> kOptional{
        XR_EXT_HAND_TRACKING_EXTENSION_NAME, XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME, XR_EXT_LOCAL_FLOOR_EXTENSION_NAME, XR_MSFT_UNBOUNDED_REFERENCE_SPACE_EXTENSION_NAME, XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME, XR_KHR_COMPOSITION_LAYER_EQUIRECT2_EXTENSION_NAME, XR_KHR_COMPOSITION_LAYER_CUBE_EXTENSION_NAME, XR_EXT_FUTURE_EXTENSION_NAME, XR_EXT_SPATIAL_ENTITY_EXTENSION_NAME, XR_EXT_SPATIAL_ANCHOR_EXTENSION_NAME, XR_MSFT_SPATIAL_ANCHOR_EXTENSION_NAME, XR_FB_FOVEATION_EXTENSION_NAME, XR_FB_FOVEATION_CONFIGURATION_EXTENSION_NAME, XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME, XR_EXT_SPATIAL_CONTAINER_EXTENSION_NAME, XR_EXT_SPATIAL_CONTAINER_SELF_RENDERING_EXTENSION_NAME, XR_EXT_RENDER_MODEL_EXTENSION_NAME, XR_EXT_INTERACTION_RENDER_MODEL_EXTENSION_NAME, XR_FB_BODY_TRACKING_EXTENSION_NAME, XR_META_BODY_TRACKING_FULL_BODY_EXTENSION_NAME, XR_BD_BODY_TRACKING_EXTENSION_NAME, XR_HTC_BODY_TRACKING_EXTENSION_NAME, XR_ANDROID_FACE_TRACKING_EXTENSION_NAME, XR_FB_FACE_TRACKING2_EXTENSION_NAME, XR_BD_FACIAL_SIMULATION_EXTENSION_NAME, XR_HTC_FACIAL_TRACKING_EXTENSION_NAME,
    };

    // The views of every session, one for each eye.
    static constexpr XrViewConfigurationType kViews = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

    // Makes the instance with the extensions of the graphics APIs that the runtime offers, and those that the bindings of the graphics APIs read where the runtime offers them, such as the foveation of the swapchains of one API. Throws `std::runtime_error` with a sentence for a machine without an active runtime, a runtime that offers none of the graphics extensions or a runtime that refuses the instance.
    Instance(const Platform& platform, const App& app, std::span<const char* const> graphics, std::span<const char* const> graphicsOptional);

    [[nodiscard]] XrInstance get() const noexcept {
        return instance.get();
    }

    [[nodiscard]] const std::string& getRuntimeName() const noexcept {
        return runtimeName;
    }

    // The name of the app, which names the action set of its actions for people.
    [[nodiscard]] const std::string& getAppName() const noexcept {
        return appName;
    }

    [[nodiscard]] bool hasExtension(std::string_view name) const noexcept;

    // The system of the headset that the runtime shows, or nothing while no headset is connected. Throws `std::runtime_error` for any other failure of the runtime.
    [[nodiscard]] std::optional<XrSystemId> findSystem() const;

    // The ways that the headset mixes the views with the world, in the order that the runtime prefers, without those that the engine does not know.
    [[nodiscard]] std::vector<XrEnvironmentBlendMode> listBlendModes(XrSystemId system) const;

    // What the system says of one of its extensions, such as whether it tracks the hands of the person, through the struct that the extension chains to the properties of the system.
    template <typename T> [[nodiscard]] T readProperties(XrSystemId system, XrStructureType type) const {
        T extension{};
        extension.type = type;
        XrSystemProperties properties{.type = XR_TYPE_SYSTEM_PROPERTIES, .next = &extension, .systemId = XR_NULL_SYSTEM_ID, .vendorId = 0, .systemName = {}, .graphicsProperties = {}, .trackingProperties = {}};
        gpu::openxr::Results::check(xrGetSystemProperties(get(), system, &properties), "describe its headset");
        return extension;
    }

    // Finds a function of an extension. Throws `std::runtime_error` with a sentence that says what the runtime could not do, such as `find the functions of its anchors`, for a runtime without it.
    template <typename T> void findFunction(const char* name, T& function, std::string_view action) const {
        gpu::openxr::Results::check(xrGetInstanceProcAddr(get(), name, reinterpret_cast<PFN_xrVoidFunction*>(&function)), action);
    }

    // Reads the path of OpenXR as its text, such as the path of an interaction profile.
    [[nodiscard]] std::string toText(XrPath path) const;
    [[nodiscard]] XrPath toPath(std::string_view text) const;

  private:
    [[nodiscard]] static std::vector<std::string> listOffered();
    [[nodiscard]] static XrInstance create(const Platform& platform, const App& app, const std::vector<const char*>& enabled);

    Handle<XrInstance, &xrDestroyInstance> instance;
    std::vector<std::string> extensions;
    std::string runtimeName;
    std::string appName;
};

} // namespace haylen::platform::openxr
