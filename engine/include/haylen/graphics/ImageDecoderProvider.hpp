// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `d13b09212d6e8ebffd5a87813760d54f911f7bc282cedfc04e2a38519b9ba3e7`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/ImageDecoderClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.ImageDecoder`, whose object fills the table of the contract with the functions of the class.
class ImageDecoderProvider {
  public:
    virtual ~ImageDecoderProvider() = default;

    ImageDecoderProvider(const ImageDecoderProvider&) = delete;
    ImageDecoderProvider& operator=(const ImageDecoderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ImageDecoderClient getClient() noexcept {
        return ImageDecoderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ImageDecoderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ImageDecoderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listExtensions(HaylenSink extensions) noexcept = 0;
    [[nodiscard]] virtual bool recognizes(std::span<const std::byte> file) = 0;
    [[nodiscard]] virtual ImageDecoderClient::Size measure(std::span<const std::byte> file) = 0;
    virtual void decode(std::span<const std::byte> file, varn_dataview* target) = 0;

  protected:
    ImageDecoderProvider() = default;

  private:
    static void listExtensionsEntry(void* self, HaylenSink extensions) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<ImageDecoderProvider*>(self)->listExtensions(extensions); });
    }

    static HaylenResult recognizesEntry(void* self, HaylenBytes file, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<ImageDecoderProvider*>(self)->recognizes(haylen::core::ContractValues::fromC(file)); });
    }

    static HaylenResult measureEntry(void* self, HaylenBytes file, HaylenGraphicsImageDecoderSize* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = ImageDecoderClient::Size::toC(static_cast<ImageDecoderProvider*>(self)->measure(haylen::core::ContractValues::fromC(file))); });
    }

    static HaylenResult decodeEntry(void* self, HaylenBytes file, varn_dataview* target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<ImageDecoderProvider*>(self)->decode(haylen::core::ContractValues::fromC(file), target); });
    }

    [[nodiscard]] static const HaylenGraphicsImageDecoderTable& getTable() noexcept {
        static constexpr HaylenGraphicsImageDecoderTable table{.listExtensions = &ImageDecoderProvider::listExtensionsEntry, .recognizes = &ImageDecoderProvider::recognizesEntry, .measure = &ImageDecoderProvider::measureEntry, .decode = &ImageDecoderProvider::decodeEntry};
        return table;
    }
};

} // namespace haylen::graphics
