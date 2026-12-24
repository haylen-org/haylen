// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `1feb577302242fd28e0583190832bbb51f983307f17ca40df435e6c3755fa6ab`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Extension`, whose object fills the table of the contract with the functions of the class.
class ExtensionProvider {
  public:
    virtual ~ExtensionProvider() = default;

    ExtensionProvider(const ExtensionProvider&) = delete;
    ExtensionProvider& operator=(const ExtensionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExtensionClient getClient() noexcept {
        return ExtensionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExtensionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExtensionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    virtual void listFeatures(std::string_view runtime, RuntimeClient::Mode mode, HaylenSink features) noexcept = 0;
    virtual void start(SessionClient /*session*/, TrackingClient /*tracking*/) {}
    virtual void update(SessionClient /*session*/, const SessionClient::Frame& /*frame*/) {}
    virtual void stop(SessionClient /*session*/) noexcept {}

  protected:
    ExtensionProvider() = default;

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ExtensionClient::kName, "getName", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ExtensionProvider*>(self)->getName()); });
    }

    static void listFeaturesEntry(void* self, HaylenString runtime, uint32_t mode, HaylenSink features) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ExtensionClient::kName, "listFeatures", {}}, [&]() noexcept { static_cast<ExtensionProvider*>(self)->listFeatures(haylen::core::ContractValues::fromC(runtime), static_cast<RuntimeClient::Mode>(mode), features); });
    }

    static HaylenResult startEntry(void* self, HaylenObject session, HaylenObject tracking, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ExtensionClient::kName, "start", {}}, [&] {
            haylen::core::ContractArguments::require(session, ExtensionClient::kName, "start", "session");
            haylen::core::ContractArguments::require(tracking, ExtensionClient::kName, "start", "tracking");
            static_cast<ExtensionProvider*>(self)->start(SessionClient(session), TrackingClient(tracking));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenObject session, const HaylenXrSessionFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ExtensionClient::kName, "update", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_XR_SESSION_FRAME_TYPE, "haylen.xr.Session.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<ExtensionProvider*>(self)->getKnownChains(), ExtensionClient::kName, "update");
            haylen::core::ContractArguments::require(session, ExtensionClient::kName, "update", "session");
            static_cast<ExtensionProvider*>(self)->update(SessionClient(session), SessionClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static void stopEntry(void* self, HaylenObject session) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ExtensionClient::kName, "stop", {}}, [&]() noexcept -> void {
            if (!haylen::core::ContractArguments::admit(session, ExtensionClient::kName, "stop", "session")) {
                return;
            }
            static_cast<ExtensionProvider*>(self)->stop(SessionClient(session));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenXrExtensionTable& getTable() noexcept {
        static constexpr HaylenXrExtensionTable table{.getName = &ExtensionProvider::getNameEntry, .listFeatures = &ExtensionProvider::listFeaturesEntry, .start = &ExtensionProvider::startEntry, .update = &ExtensionProvider::updateEntry, .stop = &ExtensionProvider::stopEntry};
        return table;
    }
};

} // namespace haylen::xr
