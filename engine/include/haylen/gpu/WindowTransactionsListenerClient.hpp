// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `e7758a624ac05e486d0ac92b315daaa5938b6052169599c4227f4b757b18714d`.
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
