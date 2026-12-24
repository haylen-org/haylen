#pragma once

#include <utility>

#include "haylen/gpu/GraphicsPreparationClient.hpp"

namespace haylen::gpu {

// The preparation of a program by a device of a plugin, which the device of the engine holds until nothing else asks for it, so the plugin hears its release on the frame thread whatever thread let go of the shader last.
class ContractPreparation final {
  public:
    explicit ContractPreparation(GraphicsPreparationClient preparation) noexcept : client(preparation) {}
    ~ContractPreparation() {
        release();
    }

    ContractPreparation(const ContractPreparation&) = delete;
    ContractPreparation& operator=(const ContractPreparation&) = delete;

    [[nodiscard]] bool isDone() const noexcept {
        return !client.isPresent() || client.isDone();
    }

    // Lets go of the preparation of the plugin as its device ends, after which it counts as done.
    void release() noexcept {
        if (client.isPresent()) {
            std::exchange(client, {}).release();
        }
    }

  private:
    GraphicsPreparationClient client;
};

} // namespace haylen::gpu
