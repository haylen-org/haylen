#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/style/StyleBlock.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

// The style of a node or of one of its parts: the values for every case and the blocks of the states and conditions that change them, kept in the order they apply, and the values that the node moves from as it mounts, `appear`, and to as it leaves its GUI, `disappear`.
class PartStyle final {
  public:
    using Block = std::pair<StyleKey, StyleBlock>;

    // The moments a node moves between its style and the values of an edge of its life.
    enum class Edge : std::uint8_t {
        Appear,
        Disappear,
    };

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

    // The values of an edge, or null when the style sets none, which apply over the values of the style for the case the node is in.
    [[nodiscard]] const StyleBlock* findEdge(Edge edge) const noexcept {
        return edge == Edge::Appear ? appear.get() : disappear.get();
    }
    void setEdge(Edge edge, StyleBlock values) {
        (edge == Edge::Appear ? appear : disappear) = std::make_shared<const StyleBlock>(std::move(values));
    }

    // Every state and condition that a block names, which tells the keys that resolve alike apart.
    [[nodiscard]] StyleKey getKeys() const noexcept {
        return keys;
    }

    // Sets on the values every value of the base and of each block whose states and conditions the key holds, in the order they apply.
    void applyTo(StyleBlock& values, StyleKey key) const;

    // What changes between the values for two keys, from the blocks that apply for one of them alone.
    [[nodiscard]] std::uint8_t getReach(StyleKey from, StyleKey to) const noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return base.isEmpty() && blocks.empty() && appear == nullptr && disappear == nullptr;
    }

    friend bool operator==(const PartStyle& first, const PartStyle& second) {
        return first.base == second.base && first.blocks == second.blocks && first.keys == second.keys && isSameEdge(first.appear, second.appear) && isSameEdge(first.disappear, second.disappear);
    }

  private:
    [[nodiscard]] static bool isSameEdge(const std::shared_ptr<const StyleBlock>& first, const std::shared_ptr<const StyleBlock>& second) noexcept {
        return first == second || (first != nullptr && second != nullptr && *first == *second);
    }

    StyleBlock base;
    std::vector<Block> blocks;
    StyleKey keys;
    std::shared_ptr<const StyleBlock> appear;
    std::shared_ptr<const StyleBlock> disappear;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::PartStyle::Edge> : EnumTable<haylen::ui::PartStyle::Edge> {
    static constexpr std::array<Entry, 2> kNames{{{"appear", Value::Appear}, {"disappear", Value::Disappear}}};
};

} // namespace haylen::core
