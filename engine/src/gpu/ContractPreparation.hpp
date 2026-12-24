#pragma once

#include "haylen/gpu/GraphicsPreparationClient.hpp"

namespace haylen::gpu {

// The preparation of a program by a device of a plugin, which it lets go of as it ends.
class ContractPreparation final {
  public:
    explicit ContractPreparation(GraphicsPreparationClient preparation) noexcept : client(preparation) {}
    ~ContractPreparation() {
        client.release();
    }

    ContractPreparation(const ContractPreparation&) = delete;
    ContractPreparation& operator=(const ContractPreparation&) = delete;

    [[nodiscard]] bool isDone() const noexcept {
        return client.isDone();
    }

  private:
    GraphicsPreparationClient client;
};

} // namespace haylen::gpu
