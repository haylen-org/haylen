// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `f175e333de2285fa7119859ddc823c330b0e5a9b428c555b7c203e8dd113a2d7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakersClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Matchmakers`, whose object fills the table of the contract with the functions of the class.
class MatchmakersProvider {
  public:
    virtual ~MatchmakersProvider() = default;

    MatchmakersProvider(const MatchmakersProvider&) = delete;
    MatchmakersProvider& operator=(const MatchmakersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MatchmakersClient getClient() noexcept {
        return MatchmakersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MatchmakersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MatchmakersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] MatchmakersClient getInner() const noexcept {
        return MatchmakersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, MatchmakerClient matchmaker, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle matchmaker) = 0;
    [[nodiscard]] virtual MatchmakerClient find(std::string_view name) = 0;

  protected:
    MatchmakersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject matchmaker, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<MatchmakerClient>(matchmaker, MatchmakersClient::kName, "add", "matchmaker");
            haylen::core::ContractArguments::requireOwner(owner, MatchmakersClient::kName, "add", "owner");
            *result = static_cast<MatchmakersProvider*>(self)->add(haylen::core::ContractValues::fromC(name), MatchmakerClient(matchmaker), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle matchmaker, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakersClient::kName, "remove", {}}, [&] { static_cast<MatchmakersProvider*>(self)->remove(matchmaker); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakersClient::kName, "find", {}}, [&] { *result = static_cast<MatchmakersProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetMatchmakersTable& getTable() noexcept {
        static constexpr HaylenNetMatchmakersTable table{.add = &MatchmakersProvider::addEntry, .remove = &MatchmakersProvider::removeEntry, .find = &MatchmakersProvider::findEntry};
        return table;
    }
};

} // namespace haylen::net
