#pragma once

#include <cstdint>
#include <vector>

#include "haylen/text/Shaper.hpp"
#include "haylen/text/ShaperClient.hpp"

namespace haylen::text {

// A shaper that a plugin adds through `haylen.text.Shapers`.
class ContractShaper final : public Shaper {
  public:
    explicit ContractShaper(ShaperClient shaper) noexcept : client(shaper) {}

    [[nodiscard]] bool shape(const Source& font, const Font::Run& run, std::vector<Glyph>& glyphs) override;
    void releaseFont(std::uint64_t font) noexcept override;

  private:
    static void collect(void* user, const void* item);

    ShaperClient client;
};

} // namespace haylen::text
