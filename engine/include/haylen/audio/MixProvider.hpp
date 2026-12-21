// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `8dcc42f648f41d85df1b8f33a148a4506138c9bb0fbb56cdad030937d558ba88`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/audio/MixClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Mix`, whose object fills the table of the contract with the functions of the class.
class MixProvider {
  public:
    virtual ~MixProvider() = default;

    MixProvider(const MixProvider&) = delete;
    MixProvider& operator=(const MixProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MixClient getClient() noexcept {
        return MixClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MixProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MixProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::span<const std::byte> render(std::uint32_t frames) noexcept = 0;

  protected:
    MixProvider() = default;

  private:
    static HaylenBytes renderEntry(void* self, uint32_t frames) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<MixProvider*>(self)->render(frames)); });
    }

    [[nodiscard]] static const HaylenAudioMixTable& getTable() noexcept {
        static constexpr HaylenAudioMixTable table{.render = &MixProvider::renderEntry};
        return table;
    }
};

} // namespace haylen::audio
