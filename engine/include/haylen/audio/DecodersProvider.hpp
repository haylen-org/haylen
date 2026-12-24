// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `8a094361a2565e332aa7f87b7885c8101dd2930738cf3ae81bfc929af2bfffdc`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/DecodersClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Decoders`, whose object fills the table of the contract with the functions of the class.
class DecodersProvider {
  public:
    virtual ~DecodersProvider() = default;

    DecodersProvider(const DecodersProvider&) = delete;
    DecodersProvider& operator=(const DecodersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DecodersClient getClient() noexcept {
        return DecodersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DecodersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DecodersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(DecoderClient decoder, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle decoder) = 0;
    [[nodiscard]] virtual SoundStreamClient open(haylen::io::PackageReaderClient file) = 0;

  protected:
    DecodersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DecodersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::require(decoder, DecodersClient::kName, "add", "decoder");
            *result = static_cast<DecodersProvider*>(self)->add(DecoderClient(decoder), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle decoder, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DecodersClient::kName, "remove", {}}, [&] { static_cast<DecodersProvider*>(self)->remove(decoder); });
    }

    static HaylenResult openEntry(void* self, HaylenObject file, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractArguments::require(file, DecodersClient::kName, "open", "file");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            });
            *result = static_cast<DecodersProvider*>(self)->open(haylen::io::PackageReaderClient(file)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioDecodersTable& getTable() noexcept {
        static constexpr HaylenAudioDecodersTable table{.add = &DecodersProvider::addEntry, .remove = &DecodersProvider::removeEntry, .open = &DecodersProvider::openEntry};
        return table;
    }
};

} // namespace haylen::audio
