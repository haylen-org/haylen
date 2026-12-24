// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `a304c0788d7bc94bf4453ba972610804c29e0cefb77fdc6f952f60fb73980467`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/text/FontFaceClient.hpp"
#include "haylen/text/FontFormatClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.FontFormat`, whose object fills the table of the contract with the functions of the class.
class FontFormatProvider {
  public:
    virtual ~FontFormatProvider() = default;

    FontFormatProvider(const FontFormatProvider&) = delete;
    FontFormatProvider& operator=(const FontFormatProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FontFormatClient getClient() noexcept {
        return FontFormatClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FontFormatProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FontFormatProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listExtensions(HaylenSink extensions) noexcept = 0;
    [[nodiscard]] virtual bool recognizes(std::span<const std::byte> file) = 0;
    [[nodiscard]] virtual FontFormatClient::Kind getKind(std::span<const std::byte> file) = 0;
    virtual void unpack(std::span<const std::byte> /*file*/, HaylenSink /*chunks*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The format packs no OpenType font.");
    }
    [[nodiscard]] virtual FontFaceClient open(std::span<const std::byte> /*file*/, std::uint32_t /*index*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The format opens no face.");
    }

  protected:
    FontFormatProvider() = default;

  private:
    static void listExtensionsEntry(void* self, HaylenSink extensions) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<FontFormatProvider*>(self)->listExtensions(extensions); });
    }

    static HaylenResult recognizesEntry(void* self, HaylenBytes file, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FontFormatProvider*>(self)->recognizes(haylen::core::ContractValues::fromC(file)); });
    }

    static HaylenResult getKindEntry(void* self, HaylenBytes file, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<std::uint32_t>(static_cast<FontFormatProvider*>(self)->getKind(haylen::core::ContractValues::fromC(file))); });
    }

    static HaylenResult unpackEntry(void* self, HaylenBytes file, HaylenSink chunks, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<FontFormatProvider*>(self)->unpack(haylen::core::ContractValues::fromC(file), chunks); });
    }

    static HaylenResult openEntry(void* self, HaylenBytes file, uint32_t index, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FontFormatProvider*>(self)->open(haylen::core::ContractValues::fromC(file), index).getObject(); });
    }

    [[nodiscard]] static const HaylenTextFontFormatTable& getTable() noexcept {
        static constexpr HaylenTextFontFormatTable table{.listExtensions = &FontFormatProvider::listExtensionsEntry, .recognizes = &FontFormatProvider::recognizesEntry, .getKind = &FontFormatProvider::getKindEntry, .unpack = &FontFormatProvider::unpackEntry, .open = &FontFormatProvider::openEntry};
        return table;
    }
};

} // namespace haylen::text
