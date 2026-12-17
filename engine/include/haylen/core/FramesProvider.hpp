// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `870e63715b811c42210a620d8a63a3a980ffbce35355174927100e1f7c070ea3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/FramesClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Frames`, whose object fills the table of the contract with the functions of the class.
class FramesProvider {
  public:
    virtual ~FramesProvider() = default;

    FramesProvider(const FramesProvider&) = delete;
    FramesProvider& operator=(const FramesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FramesClient getClient() noexcept {
        return FramesClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void requestFrame(HaylenOwner target) = 0;
    virtual void markIncomplete() noexcept = 0;
    [[nodiscard]] virtual FramesClient::Marker getMarker() noexcept = 0;

  protected:
    FramesProvider() = default;

  private:
    static HaylenResult requestFrameEntry(void* self, HaylenOwner target, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, FramesClient::kName, "requestFrame", {}}, [&] { static_cast<FramesProvider*>(self)->requestFrame(target); });
    }

    static void markIncompleteEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, FramesClient::kName, "markIncomplete", {}}, [&]() noexcept { static_cast<FramesProvider*>(self)->markIncomplete(); });
    }

    static void getMarkerEntry(void* self, HaylenCoreFramesMarker* result) noexcept {
        core::ContractGuard::call([&]() noexcept { *result = FramesClient::Marker::toC(static_cast<FramesProvider*>(self)->getMarker()); });
    }

    [[nodiscard]] static const HaylenCoreFramesTable& getTable() noexcept {
        static constexpr HaylenCoreFramesTable table{.requestFrame = &FramesProvider::requestFrameEntry, .markIncomplete = &FramesProvider::markIncompleteEntry, .getMarker = &FramesProvider::getMarkerEntry};
        return table;
    }
};

} // namespace haylen::core
