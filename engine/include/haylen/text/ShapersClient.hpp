// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `50d23afd176cf1cab10e560d51488eb82c2599c5766fe2953fdbf0947689253c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/ShaperClient.hpp"

namespace haylen::text {

// The client of the service `haylen.text.Shapers`, which calls the table of its provider. The shapers of text, which each run of text asks from the one added last, and which leave to the engine the runs that none of them shapes. Bitmap fonts set one glyph for each letter and ask no shaper. Text that is laid out already is laid out again once a shaper is added or leaves.
class ShapersClient final {
  public:
    static constexpr std::string_view kName = "haylen.text.Shapers";

    ShapersClient() = default;
    explicit ShapersClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextShapersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(ShaperClient shaper, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, shaper.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle shaper) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, shaper, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTextShapersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
