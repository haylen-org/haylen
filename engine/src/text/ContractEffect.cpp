#include "text/ContractEffect.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "text/ContractEffectParameters.hpp"

namespace haylen::text {

ContractEffect::ContractEffect(EffectClient effect) : client(effect) {
    if (!client.isPresent()) {
        throw std::invalid_argument("A text effect was added without the object that changes its glyphs.");
    }
}

// The call takes the storage with it, so another text that the plugin lays out meanwhile with the same effect never changes the glyphs of this one.
void ContractEffect::apply(const Effect::Run& run, const Effect::Parameters& parameters) {
    std::vector<HaylenTextEffectGlyph> glyphs = std::move(storage);
    glyphs.clear();
    for (const Effect::Glyph& glyph : run.glyphs) {
        glyphs.push_back(EffectClient::Glyph::toC({
            .index = static_cast<std::uint32_t>(glyph.index),
            .character = static_cast<std::uint32_t>(glyph.character),
            .codePoint = glyph.codePoint,
            .position = glyph.position,
            .offset = glyph.offset,
            .color = glyph.color,
            .visible = glyph.visible,
        }));
    }

    ContractEffectParameters attributes(parameters);
    client.apply({.time = run.time, .glyphs = glyphs}, attributes.getClient());

    for (std::size_t index = 0; index < glyphs.size(); ++index) {
        Effect::Glyph& glyph = run.glyphs[index];
        glyph.offset = core::ContractValues::fromC(glyphs[index].offset);
        glyph.color = core::ContractValues::fromC(glyphs[index].color);
        glyph.visible = glyphs[index].visible;
    }

    storage = std::move(glyphs);
}

} // namespace haylen::text
