#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GraphicsReadbackClient.hpp"

namespace haylen::gpu {

// A copy to memory that a device of a plugin makes, which it lets go of as it ends and which fails unless it brings as many bytes as the engine asked for.
class ContractReadback final : public Device::Readback {
  public:
    ContractReadback(GraphicsReadbackClient readback, std::size_t wanted) noexcept : client(readback), size(wanted) {}
    ~ContractReadback() override;
    ContractReadback(const ContractReadback&) = delete;
    ContractReadback& operator=(const ContractReadback&) = delete;

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> poll() override;

  private:
    GraphicsReadbackClient client;
    std::size_t size;
};

} // namespace haylen::gpu
