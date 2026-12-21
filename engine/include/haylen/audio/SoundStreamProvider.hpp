// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `4941a398b4f0ecaaad61a0ca10893bab12c7581ec656d3862b38b074f1205d33`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.SoundStream`, whose object fills the table of the contract with the functions of the class.
class SoundStreamProvider {
  public:
    virtual ~SoundStreamProvider() = default;

    SoundStreamProvider(const SoundStreamProvider&) = delete;
    SoundStreamProvider& operator=(const SoundStreamProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SoundStreamClient getClient() noexcept {
        return SoundStreamClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SoundStreamProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SoundStreamProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SoundStreamClient::Format getFormat() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t read(varn_dataview* target) = 0;
    virtual void seek(std::uint64_t frame) = 0;
    virtual void release() noexcept = 0;

  protected:
    SoundStreamProvider() = default;

  private:
    static void getFormatEntry(void* self, HaylenAudioSoundStreamFormat* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = SoundStreamClient::Format::toC(static_cast<SoundStreamProvider*>(self)->getFormat()); });
    }

    static HaylenResult readEntry(void* self, varn_dataview* target, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<SoundStreamProvider*>(self)->read(target); });
    }

    static HaylenResult seekEntry(void* self, uint64_t frame, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<SoundStreamProvider*>(self)->seek(frame); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<SoundStreamProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAudioSoundStreamTable& getTable() noexcept {
        static constexpr HaylenAudioSoundStreamTable table{.getFormat = &SoundStreamProvider::getFormatEntry, .read = &SoundStreamProvider::readEntry, .seek = &SoundStreamProvider::seekEntry, .release = &SoundStreamProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
