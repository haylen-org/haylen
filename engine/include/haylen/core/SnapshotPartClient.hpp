// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `6c452b75c05e32bc69cef5af891cddcf213efd8dba3d41e8f82fe4d8163f1127`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.SnapshotPart`, which calls the table of its provider. A part of the state of an app that the steps of its simulation change, such as the bodies of a physics world or the state of a game, which a plugin adds to `Snapshots` under a name. The part keeps its own states by the number of their steps, so it holds whatever it needs to come back, such as the objects that a step destroyed.
class SnapshotPartClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.SnapshotPart";

    SnapshotPartClient() = default;
    explicit SnapshotPartClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreSnapshotPartTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->save == nullptr) {
            return "the function \"save\"";
        }
        if (table->restore == nullptr) {
            return "the function \"restore\"";
        }
        if (table->discard == nullptr) {
            return "the function \"discard\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t save(std::uint64_t step) const {
        uint64_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, step, &result, failure.getError());
        failure.check(code, kName, "save");
        return result;
    }

    void restore(std::uint64_t step) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, step, failure.getError());
        failure.check(code, kName, "restore");
    }

    void discard(std::uint64_t before) const noexcept {
        table->discard(self, before);
    }

  private:
    const HaylenCoreSnapshotPartTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
