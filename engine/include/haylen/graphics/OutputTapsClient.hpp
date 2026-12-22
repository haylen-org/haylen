// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `1ef89f43afdb9fdba422396b20bd97b3f0a77c542d0fea5901542ff9738f2ec3`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/OutputTapClient.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.OutputTaps`, which calls the table of its provider. The taps of plugins, which hear the image of every output of the app in every frame, until they are removed or their owners end.
class OutputTapsClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics.OutputTaps";

    OutputTapsClient() = default;
    explicit OutputTapsClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsOutputTapsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(OutputTapClient tap, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, tap.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle tap) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, tap, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphicsOutputTapsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
