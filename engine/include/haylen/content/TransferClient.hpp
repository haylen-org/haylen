// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `6a9c18a5097c4e28fbcb9e0106fdca7ba60cd471b69d096a04685608c46813ee`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The client of the interface `haylen.content.Transfer`, which calls the table of its provider. One download that a transport runs for the content manager. The content manager lets it go once with `release`, which ends a download that still runs without reporting anything more, and no call reaches it after that.
class TransferClient final {
  public:
    static constexpr std::string_view kName = "haylen.content.Transfer";

    TransferClient() = default;
    explicit TransferClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentTransferTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->cancel == nullptr) {
            return "the function \"cancel\"";
        }
        if (table->isActive == nullptr) {
            return "the function \"isActive\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void cancel() const noexcept {
        table->cancel(self);
    }

    [[nodiscard]] bool isActive() const noexcept {
        return table->isActive(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenContentTransferTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
