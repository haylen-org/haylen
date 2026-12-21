// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `46a77d7d8642318b7b73fb0097528d06c0394a5fd48e9b820c95e106d3a4f6ea`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/GlyphSetClient.hpp"

namespace haylen::input {

// The client of the service `haylen.input.GlyphSets`, which calls the table of its provider. The sets of glyphs that plugins and the app add. A prompt asks the sets for the glyph of a control from the set added last to the first, and the first set that has one answers.
class GlyphSetsClient final {
  public:
    static constexpr std::string_view kName = "haylen.input.GlyphSets";

    GlyphSetsClient() = default;
    explicit GlyphSetsClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputGlyphSetsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(GlyphSetClient set, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, set.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle set) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, set, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenInputGlyphSetsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
