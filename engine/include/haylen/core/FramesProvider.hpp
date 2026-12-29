// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `d84818741c6924fd313f7fce393989dfc88527cb6aced7a48ff388fec34c19f1`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FramesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FramesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FramesClient getInner() const noexcept {
        return FramesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void requestFrame(HaylenOwner target) = 0;
    virtual void requestFrameAfter(HaylenOwner target, double seconds) = 0;
    virtual void markIncomplete() noexcept = 0;
    [[nodiscard]] virtual FramesClient::Marker getMarker() noexcept = 0;

  protected:
    FramesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult requestFrameEntry(void* self, HaylenOwner target, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, FramesClient::kName, "requestFrame", {}}, [&] { static_cast<FramesProvider*>(self)->requestFrame(target); });
    }

    static HaylenResult requestFrameAfterEntry(void* self, HaylenOwner target, double seconds, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, FramesClient::kName, "requestFrameAfter", {}}, [&] { static_cast<FramesProvider*>(self)->requestFrameAfter(target, seconds); });
    }

    static void markIncompleteEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, FramesClient::kName, "markIncomplete", {}}, [&]() noexcept { static_cast<FramesProvider*>(self)->markIncomplete(); });
    }

    static void getMarkerEntry(void* self, HaylenCoreFramesMarker* result) noexcept {
        core::ContractGuard::call([&]() noexcept { *result = FramesClient::Marker::toC(static_cast<FramesProvider*>(self)->getMarker()); });
    }

    [[nodiscard]] static const HaylenCoreFramesTable& getTable() noexcept {
        static constexpr HaylenCoreFramesTable table{.requestFrame = &FramesProvider::requestFrameEntry, .requestFrameAfter = &FramesProvider::requestFrameAfterEntry, .markIncomplete = &FramesProvider::markIncompleteEntry, .getMarker = &FramesProvider::getMarkerEntry};
        return table;
    }
};

} // namespace haylen::core
