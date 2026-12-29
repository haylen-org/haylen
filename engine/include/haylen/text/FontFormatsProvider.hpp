// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `80314e6021c9b3f1067a2616fb4698cec71a0b0c5ebe987fb11b0428c5c3e8eb`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/FontFormatClient.hpp"
#include "haylen/text/FontFormatsClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.FontFormats`, whose object fills the table of the contract with the functions of the class.
class FontFormatsProvider {
  public:
    virtual ~FontFormatsProvider() = default;

    FontFormatsProvider(const FontFormatsProvider&) = delete;
    FontFormatsProvider& operator=(const FontFormatsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FontFormatsClient getClient() noexcept {
        return FontFormatsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FontFormatsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FontFormatsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FontFormatsClient getInner() const noexcept {
        return FontFormatsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(FontFormatClient format, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle format) = 0;

  protected:
    FontFormatsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject format, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FontFormatsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<FontFormatClient>(format, FontFormatsClient::kName, "add", "format");
            haylen::core::ContractArguments::requireOwner(owner, FontFormatsClient::kName, "add", "owner");
            *result = static_cast<FontFormatsProvider*>(self)->add(FontFormatClient(format), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle format, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FontFormatsClient::kName, "remove", {}}, [&] { static_cast<FontFormatsProvider*>(self)->remove(format); });
    }

    [[nodiscard]] static const HaylenTextFontFormatsTable& getTable() noexcept {
        static constexpr HaylenTextFontFormatsTable table{.add = &FontFormatsProvider::addEntry, .remove = &FontFormatsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::text
