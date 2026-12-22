#pragma once

#include <memory>

#include "gpu/openxr/Binding.hpp"
#include "haylen/gpu/Api.hpp"

namespace haylen::gpu::openxr {

// The bindings of OpenXR to the graphics APIs of the build: Vulkan, Direct3D 11 and 12 and OpenGL on Windows, Vulkan and OpenGL on Linux and Vulkan and OpenGL ES on Android.
class Bindings final {
  public:
    // The binding of a graphics API, or nothing for an API that OpenXR does not bind in this build.
    [[nodiscard]] static std::unique_ptr<Binding> make(Api api);
};

} // namespace haylen::gpu::openxr
