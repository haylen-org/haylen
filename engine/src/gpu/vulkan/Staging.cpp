#include "gpu/vulkan/Staging.hpp"

#include <cstddef>
#include <span>

namespace haylen::gpu::vulkan {

MappedReadback::Staging::Status Staging::map(MappedReadback::Mapping& mapping) {
    if (copy->queue == nullptr) {
        return Status::Failed;
    }

    const Status status = copy->queue->check(*copy);
    if (status == Status::Mapped) {
        mapping = {.bytes = std::span<const std::byte>(copy->data, static_cast<std::size_t>(copy->size)), .rowPitch = copy->rowPitch};
    }

    return status;
}

void Staging::unmap() noexcept {
    if (copy->queue != nullptr) {
        copy->queue->release(*copy);
    }
}

} // namespace haylen::gpu::vulkan
