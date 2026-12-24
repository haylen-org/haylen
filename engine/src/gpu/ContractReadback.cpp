#include "gpu/ContractReadback.hpp"

namespace haylen::gpu {

ContractReadback::~ContractReadback() {
    client.release();
}

std::optional<std::vector<std::uint8_t>> ContractReadback::poll() {
    const GraphicsReadbackClient::Copy copy = client.poll();
    if (!copy.finished) {
        return std::nullopt;
    }

    const auto* const first = reinterpret_cast<const std::uint8_t*>(copy.bytes.data());
    return std::vector<std::uint8_t>(first, first + copy.bytes.size());
}

} // namespace haylen::gpu
