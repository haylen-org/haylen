// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `a2d6e538b1a80f348562b48a82358bfffe00c213e9a28139cc13a341d4e76fc8`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.GraphicsPacer`, which calls the table of its provider. Plays the frames of a window that its GPU device paces.
class GraphicsPacerClient final {
  public:
    static constexpr std::string_view kName = "haylen.gpu.GraphicsPacer";

    GraphicsPacerClient() = default;
    explicit GraphicsPacerClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuGraphicsPacerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void play() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, failure.getError());
        failure.check(code, kName, "play");
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenGpuGraphicsPacerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
