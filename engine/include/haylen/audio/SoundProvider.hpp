// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `d717f9433bae8035cb4c8e2fd566ea7798e665c071cb096cc1d1c5066f3dee4d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Sound`, whose object fills the table of the contract with the functions of the class.
class SoundProvider {
  public:
    virtual ~SoundProvider() = default;

    SoundProvider(const SoundProvider&) = delete;
    SoundProvider& operator=(const SoundProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SoundClient getClient() noexcept {
        return SoundClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SoundProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SoundProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SoundClient::Info getInfo() noexcept = 0;
    [[nodiscard]] virtual SoundStreamClient open() = 0;
    [[nodiscard]] virtual SoundClient share() = 0;
    virtual void release() noexcept = 0;

  protected:
    SoundProvider() = default;

  private:
    static void getInfoEntry(void* self, HaylenAudioSoundInfo* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = SoundClient::Info::toC(static_cast<SoundProvider*>(self)->getInfo()); });
    }

    static HaylenResult openEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<SoundProvider*>(self)->open().getObject(); });
    }

    static HaylenResult shareEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<SoundProvider*>(self)->share().getObject(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SoundProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAudioSoundTable& getTable() noexcept {
        static constexpr HaylenAudioSoundTable table{.getInfo = &SoundProvider::getInfoEntry, .open = &SoundProvider::openEntry, .share = &SoundProvider::shareEntry, .release = &SoundProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
