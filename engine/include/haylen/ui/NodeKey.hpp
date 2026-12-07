#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace haylen::ui {

// Names a node by what it is in its GUI rather than by the object that draws it, so a node that its GUI builds again, through a replacement of children or a hot reload, has the key of the node it replaces. A node with an id of the app is named by that id wherever it moves, and any other node by its kind and its place among its siblings under the key of its parent.
class NodeKey final {
  public:
    NodeKey() = default;

    [[nodiscard]] static NodeKey forId(std::string_view id) noexcept;
    [[nodiscard]] static NodeKey forPlace(NodeKey parent, std::string_view kind, std::size_t siblingIndex) noexcept;

    [[nodiscard]] std::uint32_t getValue() const noexcept {
        return value;
    }

    friend bool operator==(const NodeKey&, const NodeKey&) = default;

    // Hashes keys for the maps that keep state by key.
    struct Hash {
        [[nodiscard]] std::size_t operator()(const NodeKey& key) const noexcept {
            return key.value;
        }
    };

  private:
    static constexpr std::uint32_t kOffsetBasis = 2166136261U;
    static constexpr std::uint32_t kPrime = 16777619U;

    explicit NodeKey(std::uint32_t hash) noexcept : value(hash) {}

    [[nodiscard]] static std::uint32_t mix(std::uint32_t hash, std::string_view bytes) noexcept;
    [[nodiscard]] static std::uint32_t mix(std::uint32_t hash, std::uint32_t number) noexcept;

    std::uint32_t value = 0;
};

} // namespace haylen::ui
