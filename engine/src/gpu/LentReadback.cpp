#include "gpu/LentReadback.hpp"

#include <optional>
#include <span>

namespace haylen::gpu {

// The receiver owns the lent object from here on and ends it with `release`.
GraphicsReadbackClient LentReadback::lend(std::unique_ptr<Device::Readback> readback) {
    auto* lent = new LentReadback(std::move(readback));
    return lent->getClient();
}

GraphicsReadbackClient::Copy LentReadback::poll() {
    std::optional<std::vector<std::uint8_t>> copy = readback->poll();
    if (!copy) {
        return {};
    }

    bytes = std::move(*copy);
    return {.finished = true, .bytes = std::as_bytes(std::span<const std::uint8_t>(bytes))};
}

void LentReadback::release() noexcept {
    delete this;
}

} // namespace haylen::gpu
