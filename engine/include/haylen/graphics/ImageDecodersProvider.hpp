// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `5ec5218bf6165a8147b4d17d6f6e79bc7e8c2f94a3ded4316af830d96fec0b12`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/ImageDecoderClient.hpp"
#include "haylen/graphics/ImageDecodersClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.ImageDecoders`, whose object fills the table of the contract with the functions of the class.
class ImageDecodersProvider {
  public:
    virtual ~ImageDecodersProvider() = default;

    ImageDecodersProvider(const ImageDecodersProvider&) = delete;
    ImageDecodersProvider& operator=(const ImageDecodersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ImageDecodersClient getClient() noexcept {
        return ImageDecodersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ImageDecodersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ImageDecodersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(ImageDecoderClient decoder, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle decoder) = 0;
    [[nodiscard]] virtual ImageDecoderClient::Size measure(std::span<const std::byte> file) = 0;
    virtual void decode(std::span<const std::byte> file, varn_dataview* target) = 0;

  protected:
    ImageDecodersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ImageDecodersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::require(decoder, ImageDecodersClient::kName, "add", "decoder");
            haylen::core::ContractArguments::requireOwner(owner, ImageDecodersClient::kName, "add", "owner");
            *result = static_cast<ImageDecodersProvider*>(self)->add(ImageDecoderClient(decoder), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle decoder, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ImageDecodersClient::kName, "remove", {}}, [&] { static_cast<ImageDecodersProvider*>(self)->remove(decoder); });
    }

    static HaylenResult measureEntry(void* self, HaylenBytes file, HaylenGraphicsImageDecoderSize* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = ImageDecoderClient::Size::toC(static_cast<ImageDecodersProvider*>(self)->measure(haylen::core::ContractValues::fromC(file))); });
    }

    static HaylenResult decodeEntry(void* self, HaylenBytes file, varn_dataview* target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<ImageDecodersProvider*>(self)->decode(haylen::core::ContractValues::fromC(file), target); });
    }

    [[nodiscard]] static const HaylenGraphicsImageDecodersTable& getTable() noexcept {
        static constexpr HaylenGraphicsImageDecodersTable table{.add = &ImageDecodersProvider::addEntry, .remove = &ImageDecodersProvider::removeEntry, .measure = &ImageDecodersProvider::measureEntry, .decode = &ImageDecodersProvider::decodeEntry};
        return table;
    }
};

} // namespace haylen::graphics
