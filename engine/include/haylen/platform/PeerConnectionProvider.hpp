// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `214374753418ae88f0d32b075d69239dfdf75093fe3c713c12f788506dc4827f`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.PeerConnection`, whose object fills the table of the contract with the functions of the class.
class PeerConnectionProvider {
  public:
    virtual ~PeerConnectionProvider() = default;

    PeerConnectionProvider(const PeerConnectionProvider&) = delete;
    PeerConnectionProvider& operator=(const PeerConnectionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PeerConnectionClient getClient() noexcept {
        return PeerConnectionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PeerConnectionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PeerConnectionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void offer() = 0;
    virtual void signal(std::string_view text) = 0;
    virtual void send(PeerConnectionClient::Channel channel, std::span<const std::byte> data) = 0;
    virtual void release() noexcept = 0;

  protected:
    PeerConnectionProvider() = default;

  private:
    static HaylenResult offerEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerConnectionClient::kName, "offer", {}}, [&] { static_cast<PeerConnectionProvider*>(self)->offer(); });
    }

    static HaylenResult signalEntry(void* self, HaylenString text, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerConnectionClient::kName, "signal", {}}, [&] { static_cast<PeerConnectionProvider*>(self)->signal(haylen::core::ContractValues::fromC(text)); });
    }

    static HaylenResult sendEntry(void* self, uint32_t channel, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerConnectionClient::kName, "send", {}}, [&] { static_cast<PeerConnectionProvider*>(self)->send(static_cast<PeerConnectionClient::Channel>(channel), haylen::core::ContractValues::fromC(data)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PeerConnectionClient::kName, "release", {}}, [&]() noexcept { static_cast<PeerConnectionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformPeerConnectionTable& getTable() noexcept {
        static constexpr HaylenPlatformPeerConnectionTable table{.offer = &PeerConnectionProvider::offerEntry, .signal = &PeerConnectionProvider::signalEntry, .send = &PeerConnectionProvider::sendEntry, .release = &PeerConnectionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
