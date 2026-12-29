// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a816e7e74627dff98e85da08b5a4e6cb080052165d397fef37c2388631ea5379`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/FrameDriverClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.FrameDriver`, whose object fills the table of the contract with the functions of the class.
class FrameDriverProvider {
  public:
    virtual ~FrameDriverProvider() = default;

    FrameDriverProvider(const FrameDriverProvider&) = delete;
    FrameDriverProvider& operator=(const FrameDriverProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FrameDriverClient getClient() noexcept {
        return FrameDriverClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FrameDriverProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FrameDriverProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FrameDriverClient getInner() const noexcept {
        return FrameDriverClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setFrameRate(std::int32_t framesPerSecond) noexcept = 0;
    [[nodiscard]] virtual FrameDriverClient::Start offer(double time, double seconds) noexcept = 0;
    [[nodiscard]] virtual double getWaitSeconds(double time) noexcept = 0;

  protected:
    FrameDriverProvider() = default;

  private:
    HaylenObject inner{};

    static void setFrameRateEntry(void* self, int32_t framesPerSecond) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameDriverClient::kName, "setFrameRate", {}}, [&]() noexcept { static_cast<FrameDriverProvider*>(self)->setFrameRate(framesPerSecond); });
    }

    static void offerEntry(void* self, double time, double seconds, HaylenPlatformFrameDriverStart* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameDriverClient::kName, "offer", {}}, [&]() noexcept { *result = FrameDriverClient::Start::toC(static_cast<FrameDriverProvider*>(self)->offer(time, seconds)); });
    }

    static double getWaitSecondsEntry(void* self, double time) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameDriverClient::kName, "getWaitSeconds", {}}, [&]() noexcept { return static_cast<FrameDriverProvider*>(self)->getWaitSeconds(time); });
    }

    [[nodiscard]] static const HaylenPlatformFrameDriverTable& getTable() noexcept {
        static constexpr HaylenPlatformFrameDriverTable table{.setFrameRate = &FrameDriverProvider::setFrameRateEntry, .offer = &FrameDriverProvider::offerEntry, .getWaitSeconds = &FrameDriverProvider::getWaitSecondsEntry};
        return table;
    }
};

} // namespace haylen::platform
