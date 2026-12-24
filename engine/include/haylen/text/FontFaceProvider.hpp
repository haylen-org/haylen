// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `2e6dee4a60b562db4a04de7974bf28904e3b3117116036269e3d78ea0365a139`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/FontFaceClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.FontFace`, whose object fills the table of the contract with the functions of the class.
class FontFaceProvider {
  public:
    virtual ~FontFaceProvider() = default;

    FontFaceProvider(const FontFaceProvider&) = delete;
    FontFaceProvider& operator=(const FontFaceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FontFaceClient getClient() noexcept {
        return FontFaceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FontFaceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FontFaceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual FontFaceClient::Metrics getMetrics() = 0;
    [[nodiscard]] virtual std::uint32_t findGlyph(char32_t codePoint) = 0;
    [[nodiscard]] virtual FontFaceClient::Glyph measure(std::uint32_t glyph) = 0;
    virtual void drawOutline(std::uint32_t /*glyph*/, HaylenSink /*segments*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The face draws no outlines, so every glyph that it draws is a colored one.");
    }
    virtual void paint(std::uint32_t /*glyph*/, std::int32_t /*width*/, std::int32_t /*height*/, varn_dataview* /*target*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The face paints no colored glyphs.");
    }
    virtual void release() noexcept = 0;

  protected:
    FontFaceProvider() = default;

  private:
    static HaylenResult getMetricsEntry(void* self, HaylenTextFontFaceMetrics* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = FontFaceClient::Metrics::toC(static_cast<FontFaceProvider*>(self)->getMetrics()); });
    }

    static HaylenResult findGlyphEntry(void* self, uint32_t codePoint, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FontFaceProvider*>(self)->findGlyph(codePoint); });
    }

    static HaylenResult measureEntry(void* self, uint32_t glyph, HaylenTextFontFaceGlyph* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = FontFaceClient::Glyph::toC(static_cast<FontFaceProvider*>(self)->measure(glyph)); });
    }

    static HaylenResult drawOutlineEntry(void* self, uint32_t glyph, HaylenSink segments, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<FontFaceProvider*>(self)->drawOutline(glyph, segments); });
    }

    static HaylenResult paintEntry(void* self, uint32_t glyph, int32_t width, int32_t height, varn_dataview* target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<FontFaceProvider*>(self)->paint(glyph, width, height, target); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<FontFaceProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenTextFontFaceTable& getTable() noexcept {
        static constexpr HaylenTextFontFaceTable table{.getMetrics = &FontFaceProvider::getMetricsEntry, .findGlyph = &FontFaceProvider::findGlyphEntry, .measure = &FontFaceProvider::measureEntry, .drawOutline = &FontFaceProvider::drawOutlineEntry, .paint = &FontFaceProvider::paintEntry, .release = &FontFaceProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::text
