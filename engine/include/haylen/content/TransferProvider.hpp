// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `90f9161fdae2f33261232c7b5299c838a5e34f619ea42c39c91b86d09c3f20c8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/TransferClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.Transfer`, whose object fills the table of the contract with the functions of the class.
class TransferProvider {
  public:
    virtual ~TransferProvider() = default;

    TransferProvider(const TransferProvider&) = delete;
    TransferProvider& operator=(const TransferProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TransferClient getClient() noexcept {
        return TransferClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TransferProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TransferProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void cancel() noexcept = 0;
    [[nodiscard]] virtual bool isActive() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    TransferProvider() = default;

  private:
    static void cancelEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TransferClient::kName, "cancel", {}}, [&]() noexcept { static_cast<TransferProvider*>(self)->cancel(); });
    }

    static bool isActiveEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TransferClient::kName, "isActive", {}}, [&]() noexcept { return static_cast<TransferProvider*>(self)->isActive(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TransferClient::kName, "release", {}}, [&]() noexcept { static_cast<TransferProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenContentTransferTable& getTable() noexcept {
        static constexpr HaylenContentTransferTable table{.cancel = &TransferProvider::cancelEntry, .isActive = &TransferProvider::isActiveEntry, .release = &TransferProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::content
