// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `3c8b6d3d587a960829e3ea6139cf128a938ae90f11470ec61f2cfc2b48354de4`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/ShaperClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.Shaper`, whose object fills the table of the contract with the functions of the class.
class ShaperProvider {
  public:
    virtual ~ShaperProvider() = default;

    ShaperProvider(const ShaperProvider&) = delete;
    ShaperProvider& operator=(const ShaperProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ShaperClient getClient() noexcept {
        return ShaperClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ShaperProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ShaperProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool shape(const ShaperClient::Font& font, const ShaperClient::Run& run, HaylenSink glyphs) = 0;
    virtual void releaseFont(std::uint64_t font) noexcept = 0;

  protected:
    ShaperProvider() = default;

  private:
    static HaylenResult shapeEntry(void* self, const HaylenTextShaperFont* font, const HaylenTextShaperRun* run, HaylenSink glyphs, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ShaperClient::kName, "shape", {{font == nullptr ? nullptr : &font->header, HAYLEN_TEXT_SHAPER_FONT_TYPE, "haylen.text.Shaper.Font"}, {run == nullptr ? nullptr : &run->header, HAYLEN_TEXT_SHAPER_RUN_TYPE, "haylen.text.Shaper.Run"}}}, [&] {
            haylen::core::ContractChain::requireKnown(font->header.next, static_cast<ShaperProvider*>(self)->getKnownChains(), ShaperClient::kName, "shape");
            haylen::core::ContractChain::requireKnown(run->header.next, static_cast<ShaperProvider*>(self)->getKnownChains(), ShaperClient::kName, "shape");
            *result = static_cast<ShaperProvider*>(self)->shape(ShaperClient::Font::fromC(*font), ShaperClient::Run::fromC(*run), glyphs);
        });
        // clang-format on
    }

    static void releaseFontEntry(void* self, uint64_t font) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ShaperClient::kName, "releaseFont", {}}, [&]() noexcept { static_cast<ShaperProvider*>(self)->releaseFont(font); });
    }

    [[nodiscard]] static const HaylenTextShaperTable& getTable() noexcept {
        static constexpr HaylenTextShaperTable table{.shape = &ShaperProvider::shapeEntry, .releaseFont = &ShaperProvider::releaseFontEntry};
        return table;
    }
};

} // namespace haylen::text
