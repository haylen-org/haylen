// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `bd5eac1068998e0463056b99f5c51ca17381d1cad76b9f382dccd7b050ba6269`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/EasingClient.hpp"

namespace haylen::tweens {

// The client of the service `haylen.tweens.Easings`, which calls the table of its provider. The easing curves that plugins add by name, which tweens and the transitions of scenes take next to the standard curves.
class EasingsClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.Easings";

    EasingsClient() = default;
    explicit EasingsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensEasingsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, EasingClient easing, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), easing.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle easing) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, easing, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTweensEasingsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
