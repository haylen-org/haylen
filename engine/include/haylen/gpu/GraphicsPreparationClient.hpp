// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `57c3a35b4666e0c8829812ff585c19aa42f0b4e6ad51f08186e117c34d06a8bb`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.GraphicsPreparation`, which calls the table of its provider. How far a GPU device came with the stages of a program that `prepareProgram` started.
class GraphicsPreparationClient final {
  public:
    static constexpr std::string_view kName = "haylen.gpu.GraphicsPreparation";

    GraphicsPreparationClient() = default;
    explicit GraphicsPreparationClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuGraphicsPreparationTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->isDone == nullptr) {
            return "the function \"isDone\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] bool isDone() const noexcept {
        return table->isDone(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGpuGraphicsPreparationTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
