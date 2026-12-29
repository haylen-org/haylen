// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `d890fbaad501697462ad858c56267973a63a1e5b4f3ae546866e312471e794c7`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/SessionClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Session`, whose object fills the table of the contract with the functions of the class.
class SessionProvider {
  public:
    virtual ~SessionProvider() = default;

    SessionProvider(const SessionProvider&) = delete;
    SessionProvider& operator=(const SessionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SessionClient getClient() noexcept {
        return SessionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SessionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SessionProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SessionClient getInner() const noexcept {
        return SessionClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle addRequest(const SessionClient::Request& request, HaylenOwner owner) = 0;
    virtual void removeRequest(HaylenHandle request) = 0;
    [[nodiscard]] virtual haylen::platform::AudioSessionClient::State getState() noexcept = 0;
    [[nodiscard]] virtual SessionClient::Yield getYield() noexcept = 0;
    virtual void endInterruption(HaylenCallback answer) = 0;

  protected:
    SessionProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addRequestEntry(void* self, const HaylenAudioSessionRequest* request, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "addRequest", {{request == nullptr ? nullptr : &request->header, HAYLEN_AUDIO_SESSION_REQUEST_TYPE, "haylen.audio.Session.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<SessionProvider*>(self)->getKnownChains(), SessionClient::kName, "addRequest");
            haylen::core::ContractArguments::requireOwner(owner, SessionClient::kName, "addRequest", "owner");
            *result = static_cast<SessionProvider*>(self)->addRequest(SessionClient::Request::fromC(*request), owner);
        });
        // clang-format on
    }

    static HaylenResult removeRequestEntry(void* self, HaylenHandle request, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "removeRequest", {}}, [&] { static_cast<SessionProvider*>(self)->removeRequest(request); });
    }

    static void getStateEntry(void* self, HaylenPlatformAudioSessionState* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getState", {}}, [&]() noexcept { *result = haylen::platform::AudioSessionClient::State::toC(static_cast<SessionProvider*>(self)->getState()); });
    }

    static uint32_t getYieldEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getYield", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SessionProvider*>(self)->getYield()); });
    }

    static HaylenResult endInterruptionEntry(void* self, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "endInterruption", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SessionProvider*>(self)->endInterruption(answer);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioSessionTable& getTable() noexcept {
        static constexpr HaylenAudioSessionTable table{.addRequest = &SessionProvider::addRequestEntry, .removeRequest = &SessionProvider::removeRequestEntry, .getState = &SessionProvider::getStateEntry, .getYield = &SessionProvider::getYieldEntry, .endInterruption = &SessionProvider::endInterruptionEntry};
        return table;
    }
};

} // namespace haylen::audio
