#include "haylen/ui/style/PartStyle.hpp"

#include <algorithm>

namespace haylen::ui {

StyleBlock& PartStyle::getBlock(StyleKey key) {
    const auto found = std::ranges::find(blocks, key, &Block::first);
    if (found != blocks.end()) {
        return found->second;
    }

    keys |= key;
    const auto place = std::ranges::find_if(blocks, [key](const Block& block) { return StyleKey::appliesBefore(key, block.first); });
    return blocks.insert(place, Block{key, StyleBlock{}})->second;
}

void PartStyle::applyTo(StyleBlock& values, StyleKey key) const {
    values.apply(base);
    for (const auto& [blockKey, block] : blocks) {
        if (key.contains(blockKey)) {
            values.apply(block);
        }
    }
}

std::uint8_t PartStyle::getReach(StyleKey from, StyleKey to) const noexcept {
    std::uint8_t reach = 0;
    for (const auto& [blockKey, block] : blocks) {
        if (from.contains(blockKey) != to.contains(blockKey)) {
            reach |= block.getReach();
        }
    }

    return reach;
}

} // namespace haylen::ui
