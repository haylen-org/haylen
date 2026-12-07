// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4ab6f2becc15d7db42f92f54680abd92dc33274f6ddba4c06acb7e4b152c146a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Memory`, which calls the table of its provider. The accounting of the memory that plugins allocate themselves, which the memory budget and the statistics of the engine count.
class MemoryClient final {
  public:
    // The memory of one category.
    struct Usage {
        std::int64_t bytes{};
        std::int64_t peak{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreMemoryUsage toC(const Usage& value) noexcept {
            HaylenCoreMemoryUsage result{};
            result.header.type = HAYLEN_CORE_MEMORY_USAGE_TYPE;
            result.header.next = value.next;
            result.bytes = value.bytes;
            result.peak = value.peak;
            return result;
        }
        [[nodiscard]] static Usage fromC(const HaylenCoreMemoryUsage& value) noexcept {
            Usage result;
            result.bytes = value.bytes;
            result.peak = value.peak;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Memory";

    MemoryClient() = default;
    explicit MemoryClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreMemoryTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void track(HaylenName category, std::int64_t bytes) const noexcept {
        table->track(self, category, bytes);
    }

    [[nodiscard]] MemoryClient::Usage getUsage(HaylenName category) const {
        HaylenCoreMemoryUsage result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getUsage(self, category, &result, failure.getError());
        failure.check(code, kName, "getUsage");
        return MemoryClient::Usage::fromC(result);
    }

  private:
    const HaylenCoreMemoryTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
