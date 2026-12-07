#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"

namespace haylen::text {

// A text in UTF-8 that editors work on, kept as a tree of chunks that knows how many bytes, code points, UTF-16 units and line feeds each part holds, so a position in any unit and the start of any line are found in logarithmic time. A document never changes: an edit returns a new document that shares every chunk it did not touch, so a copy costs nothing and a snapshot is safe to read on a worker while the frame thread edits. Offsets count bytes from the start of the text, and lines end at line feeds.
class Document final {
  public:
    // The units that a position counts in: bytes of UTF-8, code points, or the units of UTF-16 that platforms and browsers count text in.
    enum class Unit : std::uint8_t {
        Byte,
        CodePoint,
        Utf16,
    };

    Document();
    explicit Document(std::string_view text);

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] std::size_t count(Unit unit) const noexcept;

    // The lines of the text, one more than its line feeds.
    [[nodiscard]] std::size_t getLineCount() const noexcept;

    // Converts a position from one unit to another. A position of UTF-16 inside a surrogate pair stands at the start of its character, and a byte offset must lie where a character starts.
    [[nodiscard]] std::size_t convert(std::size_t position, Unit from, Unit to) const;

    // The offset where a line starts, and where it ends before its line feed.
    [[nodiscard]] std::size_t getLineStart(std::size_t line) const;
    [[nodiscard]] std::size_t getLineEnd(std::size_t line) const;

    // The line that holds an offset, where the offset of a line feed belongs to the line it ends.
    [[nodiscard]] std::size_t getLineOf(std::size_t offset) const;

    // Whether a character starts at the offset, which is true at the end of the text.
    [[nodiscard]] bool isBoundary(std::size_t offset) const;

    // The code point that starts at the offset.
    [[nodiscard]] char32_t getCodePoint(std::size_t offset) const;

    [[nodiscard]] std::string getText() const;
    [[nodiscard]] std::string getText(std::size_t begin, std::size_t end) const;
    [[nodiscard]] std::string getLine(std::size_t line) const;

    // Appends the text of a range to the string, which keeps its storage, so text read every frame allocates only when it outgrows the last one.
    void appendText(std::size_t begin, std::size_t end, std::string& output) const;

    // Returns the document with the range from `begin` to `end` replaced by the text, which must be valid UTF-8, sharing every chunk the edit does not touch.
    [[nodiscard]] Document replace(std::size_t begin, std::size_t end, std::string_view text) const;

    // Calls the function with each piece of the text of a range in order, as views into the chunks of the document, which hold whole characters.
    template <typename Visit> void visitChunks(std::size_t begin, std::size_t end, Visit&& visit) const {
        requireRange(begin, end);
        visitNode(*root, begin, end, visit);
    }

  private:
    struct Summary {
        std::size_t bytes = 0;
        std::size_t codePoints = 0;
        std::size_t utf16 = 0;
        std::size_t lineFeeds = 0;

        [[nodiscard]] std::size_t get(Unit unit) const noexcept;

        friend Summary operator+(const Summary& lhs, const Summary& rhs) noexcept {
            return {.bytes = lhs.bytes + rhs.bytes, .codePoints = lhs.codePoints + rhs.codePoints, .utf16 = lhs.utf16 + rhs.utf16, .lineFeeds = lhs.lineFeeds + rhs.lineFeeds};
        }
    };

    // A chunk of text at a leaf, or the children of an inner node, which all stand at the same depth.
    struct Node {
        Summary summary;
        std::string text;
        std::vector<std::shared_ptr<const Node>> children;

        [[nodiscard]] bool isLeaf() const noexcept {
            return children.empty();
        }
    };

    using NodePointer = std::shared_ptr<const Node>;
    using Nodes = std::vector<NodePointer>;

    // A leaf holds at most a kilobyte, an inner node at most sixteen children, and a node under the lower bounds joins a neighbor after an edit.
    static constexpr std::size_t kMaxLeaf = 1024;
    static constexpr std::size_t kMinLeaf = 256;
    static constexpr std::size_t kMaxChildren = 16;
    static constexpr std::size_t kMinChildren = 4;

    explicit Document(NodePointer node);

    template <typename Visit> static void visitNode(const Node& node, std::size_t begin, std::size_t end, Visit& visit) {
        if (node.isLeaf()) {
            if (end > begin) {
                visit(std::string_view(node.text).substr(begin, end - begin));
            }

            return;
        }

        std::size_t start = 0;
        for (const NodePointer& child : node.children) {
            const std::size_t stop = start + child->summary.bytes;
            if (stop > begin && start < end) {
                visitNode(*child, std::max(begin, start) - start, std::min(end, stop) - start, visit);
            }

            if (stop >= end) {
                return;
            }

            start = stop;
        }
    }

    [[nodiscard]] static Summary summarize(std::string_view text) noexcept;
    [[nodiscard]] static NodePointer makeLeaf(std::string text);
    [[nodiscard]] static NodePointer makeInner(Nodes children);
    [[nodiscard]] static Nodes splitLeaves(std::string_view text);
    [[nodiscard]] static Nodes groupNodes(Nodes nodes);
    [[nodiscard]] static NodePointer joinLevels(Nodes nodes);
    [[nodiscard]] static Nodes insert(const NodePointer& node, std::size_t offset, std::string_view text);
    [[nodiscard]] static NodePointer erase(const NodePointer& node, std::size_t begin, std::size_t end);
    [[nodiscard]] static bool isUnderfull(const Node& node) noexcept;
    [[nodiscard]] static Nodes merge(const NodePointer& first, const NodePointer& second);
    static void rebalance(Nodes& nodes);

    // Finds the leaf that holds a position of the unit and returns it with the summary of everything before it.
    [[nodiscard]] std::pair<const Node*, Summary> findLeaf(std::size_t position, Unit unit) const;
    [[nodiscard]] std::pair<const Node*, Summary> findLineFeed(std::size_t count) const;

    void requireRange(std::size_t begin, std::size_t end) const;
    void requireLine(std::size_t line) const;

    NodePointer root;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Document::Unit> {
    using Value = haylen::text::Document::Unit;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"byte", Value::Byte}, {"codePoint", Value::CodePoint}, {"utf16", Value::Utf16}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
