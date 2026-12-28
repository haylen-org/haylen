#include "text/ContractShaper.hpp"

#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::text {

bool ContractShaper::shape(const Source& font, const Font::Run& run, std::vector<Glyph>& glyphs) {
    const ShaperClient::Font source{.id = font.id, .file = std::as_bytes(font.file), .face = font.face, .unitsPerEm = font.unitsPerEm, .glyphCount = font.glyphCount};
    const std::span text(reinterpret_cast<const std::uint32_t*>(run.text.data()), run.text.size());
    const ShaperClient::Run part{
        .text = text,
        .begin = static_cast<std::uint32_t>(run.begin),
        .end = static_cast<std::uint32_t>(run.end),
        .script = run.script,
        .language = run.language,
        .rightToLeft = run.rightToLeft,
        .ligatures = run.ligatures,
    };
    return client.shape(source, part, HaylenSink{.write = &ContractShaper::collect, .user = &glyphs});
}

void ContractShaper::releaseFont(std::uint64_t font) noexcept {
    client.releaseFont(font);
}

void ContractShaper::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const ShaperClient::Glyph glyph = core::ContractStruct::read<ShaperClient::Glyph>(item);
        static_cast<std::vector<Glyph>*>(user)->push_back({.index = glyph.glyph, .cluster = glyph.cluster, .advance = glyph.advance, .offset = glyph.offset});
    });
    // clang-format on
}

} // namespace haylen::text
