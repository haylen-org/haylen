// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `198be7feed5887ce72c72dfb79fd8a7938e6f2b509905a68622a6d4666ed54d2`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/audio/SinkClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Sink`, whose object fills the table of the contract with the functions of the class.
class SinkProvider {
  public:
    virtual ~SinkProvider() = default;

    SinkProvider(const SinkProvider&) = delete;
    SinkProvider& operator=(const SinkProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SinkClient getClient() noexcept {
        return SinkClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SinkProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SinkProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t write(std::span<const std::byte> samples) noexcept = 0;

  protected:
    SinkProvider() = default;

  private:
    static uint64_t writeEntry(void* self, HaylenBytes samples) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<SinkProvider*>(self)->write(haylen::core::ContractValues::fromC(samples)); });
    }

    [[nodiscard]] static const HaylenAudioSinkTable& getTable() noexcept {
        static constexpr HaylenAudioSinkTable table{.write = &SinkProvider::writeEntry};
        return table;
    }
};

} // namespace haylen::audio
