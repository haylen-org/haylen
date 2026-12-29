// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `76a027dad8cc96d4d3924dd5b27efa9ff3e44ac60ae30dda262600a815d2d44d`.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DecodersClient getInner() const noexcept {
        return DecodersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(DecoderClient decoder, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle decoder) = 0;
    [[nodiscard]] virtual SoundStreamClient open(haylen::io::PackageReaderClient file) = 0;

  protected:
    DecodersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DecodersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<DecoderClient>(decoder, DecodersClient::kName, "add", "decoder");
            haylen::core::ContractArguments::requireOwner(owner, DecodersClient::kName, "add", "owner");
            *result = static_cast<DecodersProvider*>(self)->add(DecoderClient(decoder), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle decoder, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DecodersClient::kName, "remove", {}}, [&] { static_cast<DecodersProvider*>(self)->remove(decoder); });
    }

    static HaylenResult openEntry(void* self, HaylenObject file, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
        }, [&](auto& handed) {
            haylen::core::ContractArguments::requireWhole<haylen::io::PackageReaderClient>(file, DecodersClient::kName, "open", "file");
            handed.pass();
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
