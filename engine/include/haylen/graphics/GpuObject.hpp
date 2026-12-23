#pragma once

#include <memory>
#include <utility>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

class ResourceGraveyard;

// Owns an object of the GPU device, an image, a buffer, a program, a pipeline, a sampler or a set of occlusion queries, and hands it to the graveyard of the device when it goes, so the device destroys it on the frame thread once no frame in flight uses it. It moves and never copies, and an owner made empty or moved from owns nothing.
template <typename Handle> class GpuObject final {
  public:
    GpuObject() = default;
    GpuObject(std::weak_ptr<ResourceGraveyard> owner, Handle value) noexcept : graveyard(std::move(owner)), handle(value) {}
    ~GpuObject();

    GpuObject(const GpuObject&) = delete;
    GpuObject& operator=(const GpuObject&) = delete;
    GpuObject(GpuObject&& other) noexcept : graveyard(std::move(other.graveyard)), handle(std::exchange(other.handle, Handle{})) {}
    GpuObject& operator=(GpuObject&& other) noexcept {
        if (this != &other) {
            reset();
            graveyard = std::move(other.graveyard);
            handle = std::exchange(other.handle, Handle{});
        }

        return *this;
    }

    [[nodiscard]] Handle get() const noexcept {
        return handle;
    }
    [[nodiscard]] bool isValid() const noexcept {
        return handle.isValid();
    }

    // Hands the object to the graveyard now and owns nothing from here on.
    void reset() noexcept;

  private:
    std::weak_ptr<ResourceGraveyard> graveyard;
    Handle handle{};
};

extern template class GpuObject<gpu::Device::Image>;
extern template class GpuObject<gpu::Device::Buffer>;
extern template class GpuObject<gpu::Device::Program>;
extern template class GpuObject<gpu::Device::Pipeline>;
extern template class GpuObject<gpu::Device::QuerySet>;

} // namespace haylen::graphics
