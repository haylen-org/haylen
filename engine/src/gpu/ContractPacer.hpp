#pragma once

#include "haylen/gpu/GraphicsPacerClient.hpp"

namespace haylen::gpu {

// The pacer that a plugin hands a device of the engine, which lets go of it once the device plays no frame through it any more.
class ContractPacer final {
  public:
    explicit ContractPacer(GraphicsPacerClient pacer) noexcept : client(pacer) {}
    ~ContractPacer() {
        client.release();
    }

    ContractPacer(const ContractPacer&) = delete;
    ContractPacer& operator=(const ContractPacer&) = delete;

    void play() const {
        client.play();
    }

  private:
    GraphicsPacerClient client;
};

} // namespace haylen::gpu
