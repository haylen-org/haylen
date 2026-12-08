#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/ui/style/StyleBlock.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

// The style of a node or of one of its parts: the values for every case and the blocks of the states and conditions that change them, kept in the order they apply.
class PartStyle final {
  public:
    using Block = std::pair<StyleKey, StyleBlock>;

    [[nodiscard]] StyleBlock& getBase() noexcept {
        return base;
    }
    [[nodiscard]] const StyleBlock& getBase() const noexcept {
        return base;
    }
    [[nodiscard]] const std::vector<Block>& getBlocks() const noexcept {
        return blocks;
    }

    // Returns the block of a key, which joins the blocks in the order they apply the first time.
    StyleBlock& getBlock(StyleKey key);

    // Every state and condition that a block names, which tells the keys that resolve alike apart.
    [[nodiscard]] StyleKey getKeys() const noexcept {
        return keys;
    }

    // Sets on the values every value of the base and of each block whose states and conditions the key holds, in the order they apply.
    void applyTo(StyleBlock& values, StyleKey key) const;

    // What changes between the values for two keys, from the blocks that apply for one of them alone.
    [[nodiscard]] std::uint8_t getReach(StyleKey from, StyleKey to) const noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return base.isEmpty() && blocks.empty();
    }

    friend bool operator==(const PartStyle&, const PartStyle&) = default;

  private:
    StyleBlock base;
    std::vector<Block> blocks;
    StyleKey keys;
};

} // namespace haylen::ui
