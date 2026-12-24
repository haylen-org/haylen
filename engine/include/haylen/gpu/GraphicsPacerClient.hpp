// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `d077927b21ab41480f58f971bb33ca1d5f09b7f6837c8ae7dc35e2a1fdd3e937`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->play == nullptr) {
            return "the function \"play\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void play() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, failure.getError());
        failure.check(code, kName, "play");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGpuGraphicsPacerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
