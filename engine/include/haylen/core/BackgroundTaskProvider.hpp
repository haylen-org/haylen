// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `e326807602974ebb9da7b349d933cf1a04a6838db240ea6303cc46391248a4a0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/BackgroundTaskClient.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.BackgroundTask`, whose object fills the table of the contract with the functions of the class.
class BackgroundTaskProvider {
  public:
    virtual ~BackgroundTaskProvider() = default;

    BackgroundTaskProvider(const BackgroundTaskProvider&) = delete;
    BackgroundTaskProvider& operator=(const BackgroundTaskProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BackgroundTaskClient getClient() noexcept {
        return BackgroundTaskClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BackgroundTaskProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BackgroundTaskProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void finish(bool succeeded) = 0;

  protected:
    BackgroundTaskProvider() = default;

  private:
    static HaylenResult finishEntry(void* self, bool succeeded, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, BackgroundTaskClient::kName, "finish", {}}, [&] { static_cast<BackgroundTaskProvider*>(self)->finish(succeeded); });
    }

    [[nodiscard]] static const HaylenCoreBackgroundTaskTable& getTable() noexcept {
        static constexpr HaylenCoreBackgroundTaskTable table{.finish = &BackgroundTaskProvider::finishEntry};
        return table;
    }
};

} // namespace haylen::core
