// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `370c1c978d7dbd2e2343fb7ec69ba59b3ddf4c5332d40ca922d49e4e05bdb197`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/tweens/EasingClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Easing`, whose object fills the table of the contract with the functions of the class.
class EasingProvider {
  public:
    virtual ~EasingProvider() = default;

    EasingProvider(const EasingProvider&) = delete;
    EasingProvider& operator=(const EasingProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EasingClient getClient() noexcept {
        return EasingClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EasingProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EasingProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual float apply(float progress) noexcept = 0;

  protected:
    EasingProvider() = default;

  private:
    static float applyEntry(void* self, float progress) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, EasingClient::kName, "apply", {}}, [&]() noexcept { return static_cast<EasingProvider*>(self)->apply(progress); });
    }

    [[nodiscard]] static const HaylenTweensEasingTable& getTable() noexcept {
        static constexpr HaylenTweensEasingTable table{.apply = &EasingProvider::applyEntry};
        return table;
    }
};

} // namespace haylen::tweens
