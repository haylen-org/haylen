// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `cd1009ae26d8f81b7968dbedc9a5a349d7e95893a81374cda0534fb2e77f2993`.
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

    [[nodiscard]] bool isDone() const noexcept {
        return table->isDone(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenGpuGraphicsPreparationTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
