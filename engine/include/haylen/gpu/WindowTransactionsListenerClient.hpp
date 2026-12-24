// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `98111f7bd0eb47b5a423753924d8d529304b1044b22e269eda3a7dbf79ccfa19`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.WindowTransactionsListener`, which calls the table of its provider. Hears what a window did with the buffers of its transactions, from any thread.
class WindowTransactionsListenerClient final {
  public:
    static constexpr std::string_view kName = "haylen.gpu.WindowTransactionsListener";

    WindowTransactionsListenerClient() = default;
    explicit WindowTransactionsListenerClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuWindowTransactionsListenerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->released == nullptr) {
            return "the function \"released\"";
        }
        if (table->committed == nullptr) {
            return "the function \"committed\"";
        }
        return {};
    }

    void released(std::uint32_t id, std::int32_t fence) const noexcept {
        table->released(self, id, fence);
    }

    void committed() const noexcept {
        table->committed(self);
    }

  private:
    const HaylenGpuWindowTransactionsListenerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
