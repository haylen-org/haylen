// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `c7ab7cdcfc075ca844344a632594bd3170481ee7f30f867e33b6c71f42ac3933`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"

namespace haylen::text {

// The client of the service `haylen.text.LanguageSegmenters`, which calls the table of its provider. The language segmenters, which change what the Unicode rules of the engine find in every text that the engine lays out, in the order they were added, after the one of the engine for Thai. Text that is laid out already is laid out again once a segmenter is added or leaves.
class LanguageSegmentersClient final {
  public:
    static constexpr std::string_view kName = "haylen.text.LanguageSegmenters";

    LanguageSegmentersClient() = default;
    explicit LanguageSegmentersClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextLanguageSegmentersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(LanguageSegmenterClient segmenter, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, segmenter.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle segmenter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, segmenter, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTextLanguageSegmentersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
