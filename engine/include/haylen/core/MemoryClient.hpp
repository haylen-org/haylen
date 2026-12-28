// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `ef909018caaf9cf46f6e2091bd20b51a9542de867ddfc2146ac40a9918561404`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Memory`, which calls the table of its provider. The accounting of the memory that plugins allocate themselves by category, which the statistics of the engine show next to the memory of the engine.
class MemoryClient final {
  public:
    // The memory of one category.
    struct Usage {
        static constexpr std::uint64_t kType = HAYLEN_CORE_MEMORY_USAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Memory.Usage";

        std::int64_t bytes{};
        std::int64_t peak{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreMemoryUsage toC(const Usage& value) noexcept {
            HaylenCoreMemoryUsage result{};
            result.header.type = kType;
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

    // The memory of one category, with its name.
    struct Category {
        static constexpr std::uint64_t kType = HAYLEN_CORE_MEMORY_CATEGORY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Memory.Category";

        HaylenName name{};
        std::int64_t bytes{};
        std::int64_t peak{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreMemoryCategory toC(const Category& value) noexcept {
            HaylenCoreMemoryCategory result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = value.name;
            result.bytes = value.bytes;
            result.peak = value.peak;
            return result;
        }
        [[nodiscard]] static Category fromC(const HaylenCoreMemoryCategory& value) noexcept {
            Category result;
            result.name = value.name;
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

    void listUsages(HaylenSink usages) const noexcept {
        table->listUsages(self, usages);
    }

  private:
    const HaylenCoreMemoryTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
