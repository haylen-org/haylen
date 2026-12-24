#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GraphicsReadbackClient.hpp"

namespace haylen::gpu {

// A copy to memory that a device of a plugin makes, which it lets go of as it ends.
class ContractReadback final : public Device::Readback {
  public:
    explicit ContractReadback(GraphicsReadbackClient readback) noexcept : client(readback) {}
    ~ContractReadback() override;
    ContractReadback(const ContractReadback&) = delete;
    ContractReadback& operator=(const ContractReadback&) = delete;

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> poll() override;

  private:
    GraphicsReadbackClient client;
};

} // namespace haylen::gpu
