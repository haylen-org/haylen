#pragma once

#include <cstdint>
#include <span>

#include "haylen/text/FontFace.hpp"
#include "haylen/text/FontFaceClient.hpp"

namespace haylen::text {

// The face that a font format of a plugin opened, which the engine lets go with the font and the images made from it.
class ContractFontFace final : public FontFace {
  public:
    explicit ContractFontFace(FontFaceClient face) noexcept : client(face) {}
    ~ContractFontFace() override;

    [[nodiscard]] Metrics getMetrics() const override;
    [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const override;
    [[nodiscard]] Glyph measure(std::uint32_t glyph) const override;
    void drawOutline(std::uint32_t glyph, Pen& pen) const override;
    void paint(std::uint32_t glyph, int width, int height, std::span<std::uint8_t> pixels) const override;

  private:
    static void drawSegment(void* user, const void* item);

    FontFaceClient client;
};

} // namespace haylen::text
