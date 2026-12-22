// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `11e13aa7ae9727191d474d27d87f76eeae18a1b6fbd1f1e933a67e9c53c63442`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/audio/RecordingClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Recording`, whose object fills the table of the contract with the functions of the class.
class RecordingProvider {
  public:
    virtual ~RecordingProvider() = default;

    RecordingProvider(const RecordingProvider&) = delete;
    RecordingProvider& operator=(const RecordingProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RecordingClient getClient() noexcept {
        return RecordingClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RecordingProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RecordingProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual RecordingClient::Format getFormat() noexcept = 0;
    virtual void start() noexcept = 0;
    virtual void stop() noexcept = 0;
    [[nodiscard]] virtual std::string_view getFailure() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    RecordingProvider() = default;

  private:
    static void getFormatEntry(void* self, HaylenAudioRecordingFormat* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RecordingClient::kName, "getFormat", {}}, [&]() noexcept { *result = RecordingClient::Format::toC(static_cast<RecordingProvider*>(self)->getFormat()); });
    }

    static void startEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RecordingClient::kName, "start", {}}, [&]() noexcept { static_cast<RecordingProvider*>(self)->start(); });
    }

    static void stopEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RecordingClient::kName, "stop", {}}, [&]() noexcept { static_cast<RecordingProvider*>(self)->stop(); });
    }

    static HaylenString getFailureEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RecordingClient::kName, "getFailure", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<RecordingProvider*>(self)->getFailure()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RecordingClient::kName, "release", {}}, [&]() noexcept { static_cast<RecordingProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAudioRecordingTable& getTable() noexcept {
        static constexpr HaylenAudioRecordingTable table{.getFormat = &RecordingProvider::getFormatEntry, .start = &RecordingProvider::startEntry, .stop = &RecordingProvider::stopEntry, .getFailure = &RecordingProvider::getFailureEntry, .release = &RecordingProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
