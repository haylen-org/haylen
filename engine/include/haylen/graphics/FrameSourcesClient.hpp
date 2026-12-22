// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `74f142f7f6e7fce83576fb9bbbb2c89ca377c03166d4c305616d66921e3631e8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.FrameSources`, which calls the table of its provider. The sources that draw into the frames of an app besides the 2D and the 3D renderers of the engine, which take part in the frames that begin while they are added, in the order they were added. A source that leaves while a frame renders draws none of its entries from then on.
class FrameSourcesClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics.FrameSources";

    FrameSourcesClient() = default;
    explicit FrameSourcesClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsFrameSourcesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(FrameSourceClient source, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, source.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle source) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, source, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] std::uint64_t addEntry(HaylenHandle source, std::uint64_t entry, std::int32_t order) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addEntry(self, source, entry, order, &result, failure.getError());
        failure.check(code, kName, "addEntry");
        return result;
    }

    void addOffscreenEntry(HaylenHandle source, std::uint64_t entry) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addOffscreenEntry(self, source, entry, failure.getError());
        failure.check(code, kName, "addOffscreenEntry");
    }

  private:
    const HaylenGraphicsFrameSourcesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
