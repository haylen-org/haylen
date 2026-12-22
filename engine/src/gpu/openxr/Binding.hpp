#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <string_view>
#include <vector>

#include "gpu/openxr/Results.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceRequirements.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu::openxr {

// How the OpenXR runtime of the system meets the GPU device of one graphics API: the extension of OpenXR that binds the API, what the runtime needs of the device before the device exists, the session that the runtime starts on the device and the images of its swapchains, which the device draws into.
class Binding {
  public:
    // The owner that the sentences of the errors of the device name.
    static constexpr std::string_view kOwner = "The OpenXR runtime";

    Binding() = default;
    Binding(const Binding&) = delete;
    Binding& operator=(const Binding&) = delete;
    virtual ~Binding() = default;

    [[nodiscard]] virtual Api getApi() const noexcept = 0;

    // The name of the extension of OpenXR that the instance enables for the graphics API.
    [[nodiscard]] virtual const char* getExtension() const noexcept = 0;

    // Reads what the runtime needs of the device for the system, whose calls keep the instance, which outlives every device that the runtime draws with.
    [[nodiscard]] virtual DeviceRequirements require(XrInstance instance, XrSystemId system) = 0;

    // Starts the session of the system on the device of the handles, with the structs of extensions that `next` chains to the struct of the graphics API.
    [[nodiscard]] virtual XrSession createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) = 0;

    // The number of a pixel format in the graphics API, by which a swapchain names its format, or 0 for a format that the binding does not draw the views in.
    [[nodiscard]] virtual std::int64_t toFormat(Device::PixelFormat format) const noexcept = 0;

    // The images of a swapchain as the handles that `Device::importImage` takes.
    [[nodiscard]] virtual std::vector<std::uint64_t> readImages(XrSwapchain swapchain) = 0;

    // The name of the extension of OpenXR through which the runtime hands the maps of the foveation of the swapchains of the graphics API, which the device draws by, or none for an API whose swapchains the runtime foveates by itself or not at all.
    [[nodiscard]] virtual const char* getFoveationExtension() const noexcept {
        return nullptr;
    }

    // The maps of the foveation of the images of a swapchain that the runtime made with them, in the order of the images, as the handles that `foveation` of `Device::ExternalImage` takes, or none for a binding without an extension of foveation.
    [[nodiscard]] virtual std::vector<std::uint64_t> readFoveation(XrSwapchain) {
        return {};
    }

  protected:
    template <typename T> [[nodiscard]] static T load(XrInstance instance, const char* name) {
        PFN_xrVoidFunction function = nullptr;
        Results::check(xrGetInstanceProcAddr(instance, name, &function), "find a function of the extension of its graphics API");
        return reinterpret_cast<T>(function);
    }

    // Reads the images of a swapchain as the structs of the graphics API, each of the type of the struct.
    template <typename Image> [[nodiscard]] static std::vector<Image> enumerate(XrSwapchain swapchain, XrStructureType type) {
        std::uint32_t count = 0;
        Results::check(xrEnumerateSwapchainImages(swapchain, 0, &count, nullptr), "count the images of a swapchain");
        Image empty{};
        empty.type = type;
        std::vector<Image> images(count, empty);
        Results::check(xrEnumerateSwapchainImages(swapchain, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())), "list the images of a swapchain");
        return images;
    }

    template <typename T> [[nodiscard]] static T toPointer(std::uint64_t handle) noexcept {
        return reinterpret_cast<T>(static_cast<std::uintptr_t>(handle));
    }

    [[nodiscard]] static std::uint64_t toHandle(const void* pointer) noexcept {
        return reinterpret_cast<std::uintptr_t>(pointer);
    }

    [[nodiscard]] static DeviceRequirements::Version toVersion(XrVersion version) noexcept;

    // Starts a session with the struct of the graphics API that binds it to the device.
    [[nodiscard]] static XrSession create(XrInstance instance, XrSystemId system, const void* binding);
};

} // namespace haylen::gpu::openxr
