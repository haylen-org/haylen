// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `bc40db63fcbe425c16044a856d7bf635133a5497b418360611ef734f8e4a5b4f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Decoder`, whose object fills the table of the contract with the functions of the class.
class DecoderProvider {
  public:
    virtual ~DecoderProvider() = default;

    DecoderProvider(const DecoderProvider&) = delete;
    DecoderProvider& operator=(const DecoderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DecoderClient getClient() noexcept {
        return DecoderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DecoderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DecoderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listExtensions(HaylenSink extensions) noexcept = 0;
    [[nodiscard]] virtual bool recognizes(haylen::io::PackageReaderClient file) = 0;
    [[nodiscard]] virtual SoundStreamClient open(haylen::io::PackageReaderClient file) = 0;

  protected:
    DecoderProvider() = default;

  private:
    static void listExtensionsEntry(void* self, HaylenSink extensions) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<DecoderProvider*>(self)->listExtensions(extensions); });
    }

    static HaylenResult recognizesEntry(void* self, HaylenObject file, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::require(file, DecoderClient::kName, "recognizes", "file");
            *result = static_cast<DecoderProvider*>(self)->recognizes(haylen::io::PackageReaderClient(file));
        });
        // clang-format on
    }

    static HaylenResult openEntry(void* self, HaylenObject file, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractArguments::require(file, DecoderClient::kName, "open", "file");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            });
            *result = static_cast<DecoderProvider*>(self)->open(haylen::io::PackageReaderClient(file)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioDecoderTable& getTable() noexcept {
        static constexpr HaylenAudioDecoderTable table{.listExtensions = &DecoderProvider::listExtensionsEntry, .recognizes = &DecoderProvider::recognizesEntry, .open = &DecoderProvider::openEntry};
        return table;
    }
};

} // namespace haylen::audio
