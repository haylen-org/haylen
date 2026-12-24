#include "gpu/ContractReadback.hpp"

#include <format>
#include <stdexcept>

namespace haylen::gpu {

ContractReadback::~ContractReadback() {
    client.release();
}

std::optional<std::vector<std::uint8_t>> ContractReadback::poll() {
    const GraphicsReadbackClient::Copy copy = client.poll();
    if (!copy.finished) {
        return std::nullopt;
    }

    if (copy.bytes.size() != size) {
        throw std::runtime_error(std::format("The graphics device of a plugin copied {} bytes of an image or a buffer where {} were asked for. Update the plugin that brings the device, or remove it from \"plugins\" in \"haylen.json\".", copy.bytes.size(), size));
    }

    const auto* const first = reinterpret_cast<const std::uint8_t*>(copy.bytes.data());
    return std::vector<std::uint8_t>(first, first + copy.bytes.size());
}

} // namespace haylen::gpu
