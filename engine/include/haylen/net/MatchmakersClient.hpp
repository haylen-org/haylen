// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `113c889a50f364999063b991a30b64635d2810768d87f1098aec40a7c4917b78`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/MatchmakerClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Matchmakers`, which calls the table of its provider. The matchmakers that plugins add by name, where players meet before a match.
class MatchmakersClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.Matchmakers";

    MatchmakersClient() = default;
    explicit MatchmakersClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetMatchmakersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, MatchmakerClient matchmaker, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), matchmaker.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle matchmaker) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, matchmaker, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] MatchmakerClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.require(result, kName, "find");
        return MatchmakerClient(result);
    }

  private:
    const HaylenNetMatchmakersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
