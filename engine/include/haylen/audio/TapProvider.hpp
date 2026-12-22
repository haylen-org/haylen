// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `bf6372de994d3ca8dc046bf878cacf65fc710ace7cbd3f3d782a0539e357027a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/TapClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Tap`, whose object fills the table of the contract with the functions of the class.
class TapProvider {
  public:
    virtual ~TapProvider() = default;

    TapProvider(const TapProvider&) = delete;
    TapProvider& operator=(const TapProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TapClient getClient() noexcept {
        return TapClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TapProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TapProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t read(varn_dataview* target) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getDroppedFrames() noexcept = 0;
    [[nodiscard]] virtual TapClient::Format getFormat() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getAvailableFrames() noexcept = 0;
    [[nodiscard]] virtual bool isOpen() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    TapProvider() = default;

  private:
    static uint64_t readEntry(void* self, varn_dataview* target) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<TapProvider*>(self)->read(target); });
    }

    static uint64_t getDroppedFramesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<TapProvider*>(self)->getDroppedFrames(); });
    }

    static void getFormatEntry(void* self, HaylenAudioTapFormat* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = TapClient::Format::toC(static_cast<TapProvider*>(self)->getFormat()); });
    }

    static uint64_t getAvailableFramesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<TapProvider*>(self)->getAvailableFrames(); });
    }

    static bool isOpenEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<TapProvider*>(self)->isOpen(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TapClient::kName, "release", {}}, [&]() noexcept { static_cast<TapProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAudioTapTable& getTable() noexcept {
        static constexpr HaylenAudioTapTable table{.read = &TapProvider::readEntry, .getDroppedFrames = &TapProvider::getDroppedFramesEntry, .getFormat = &TapProvider::getFormatEntry, .getAvailableFrames = &TapProvider::getAvailableFramesEntry, .isOpen = &TapProvider::isOpenEntry, .release = &TapProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
