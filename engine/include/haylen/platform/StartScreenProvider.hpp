// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0a20106389151fb7de7336920b7c9a4094a21d382a1e70402386d720a7972918`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/StartScreenClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.StartScreen`, whose object fills the table of the contract with the functions of the class.
class StartScreenProvider {
  public:
    virtual ~StartScreenProvider() = default;

    StartScreenProvider(const StartScreenProvider&) = delete;
    StartScreenProvider& operator=(const StartScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StartScreenClient getClient() noexcept {
        return StartScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StartScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StartScreenProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StartScreenClient getInner() const noexcept {
        return StartScreenClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool showProgress(std::uint64_t receivedBytes, std::uint64_t totalBytes) noexcept = 0;

  protected:
    StartScreenProvider() = default;

  private:
    HaylenObject inner{};

    static bool showProgressEntry(void* self, uint64_t receivedBytes, uint64_t totalBytes) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, StartScreenClient::kName, "showProgress", {}}, [&]() noexcept { return static_cast<StartScreenProvider*>(self)->showProgress(receivedBytes, totalBytes); });
    }

    [[nodiscard]] static const HaylenPlatformStartScreenTable& getTable() noexcept {
        static constexpr HaylenPlatformStartScreenTable table{.showProgress = &StartScreenProvider::showProgressEntry};
        return table;
    }
};

} // namespace haylen::platform
