// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `44d952c0cbe07f0a1cf513c2fcb61907f3d000e91784d0c452797bf3438a1758`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.DataViews`, which calls the table of its provider. The data views that plugins in any language that calls C share with the app without a copy, which the calls of `haylen.platform.NativeCalls` carry and the JSON of answers and events names by their tokens. A view lives while a reference to it lasts. The plugin of the runtime provides it.
class DataViewsClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.DataViews";

    DataViewsClient() = default;
    explicit DataViewsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformDataViewsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] varn_dataview* allocate(std::uint64_t size) const {
        varn_dataview* result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->allocate(self, size, &result, failure.getError());
        failure.check(code, kName, "allocate");
        return result;
    }

    void retain(varn_dataview* view) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->retain(self, view, failure.getError());
        failure.check(code, kName, "retain");
    }

    void release(varn_dataview* view) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, view, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] std::span<const std::byte> read(varn_dataview* view) const {
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, view, &result, failure.getError());
        failure.check(code, kName, "read");
        return haylen::core::ContractValues::fromC(result);
    }

    void write(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, view, offset, haylen::core::ContractValues::toC(bytes), failure.getError());
        failure.check(code, kName, "write");
    }

    [[nodiscard]] std::string_view getToken(varn_dataview* view) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getToken(self, view, &result, failure.getError());
        failure.check(code, kName, "getToken");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenPlatformDataViewsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
