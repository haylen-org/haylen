#include "haylen/text/Document.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/Utf8.hpp"

namespace haylen::text {

std::size_t Document::Summary::get(Unit unit) const noexcept {
    switch (unit) {
    case Unit::Byte:
        return bytes;
    case Unit::CodePoint:
        return codePoints;
    case Unit::Utf16:
        return utf16;
    }

    return bytes;
}

Document::Document() : root(makeLeaf({})) {}

Document::Document(std::string_view text) {
    if (!core::Utf8::isValid(text)) {
        throw std::invalid_argument("The text of a document must be valid UTF-8.");
    }

    root = joinLevels(splitLeaves(text));
}

Document::Document(NodePointer node) : root(std::move(node)) {}

std::size_t Document::size() const noexcept {
    return root->summary.bytes;
}

bool Document::empty() const noexcept {
    return root->summary.bytes == 0;
}

std::size_t Document::count(Unit unit) const noexcept {
    return root->summary.get(unit);
}

std::size_t Document::getLineCount() const noexcept {
    return root->summary.lineFeeds + 1;
}

// The scan stops before the first character that the position does not reach past, so a position inside a surrogate pair stands at the start of its character.
std::size_t Document::convert(std::size_t position, Unit from, Unit to) const {
    if (position > count(from)) {
        throw std::out_of_range(std::format("The position {} lies past the end of the document, which holds {} of the unit.", position, count(from)));
    }

    const auto [leaf, before] = findLeaf(position, from);
    const std::size_t local = position - before.get(from);
    Summary walked;
    std::size_t offset = 0;
    while (offset < leaf->text.size()) {
        std::size_t next = offset;
        const char32_t codePoint = core::Utf8::decode(leaf->text, next);
        const Summary character{.bytes = next - offset, .codePoints = 1, .utf16 = codePoint > U'￿' ? 2U : 1U};
        if (walked.get(from) + character.get(from) > local) {
            break;
        }

        walked = walked + character;
        offset = next;
    }

    if (from == Unit::Byte && walked.bytes != local) {
        throw std::invalid_argument(std::format("The offset {} falls inside a character of the document. Give offsets where characters start.", position));
    }

    return before.get(to) + walked.get(to);
}

std::size_t Document::getLineStart(std::size_t line) const {
    requireLine(line);
    if (line == 0) {
        return 0;
    }

    const auto [leaf, before] = findLineFeed(line);
    std::size_t remaining = line - before.lineFeeds;
    for (std::size_t index = 0; index < leaf->text.size(); ++index) {
        if (leaf->text[index] == '\n' && --remaining == 0) {
            return before.bytes + index + 1;
        }
    }

    throw std::logic_error("The tree of a document counted a line feed that its leaf does not hold.");
}

std::size_t Document::getLineEnd(std::size_t line) const {
    requireLine(line);
    return line + 1 < getLineCount() ? getLineStart(line + 1) - 1 : size();
}

std::size_t Document::getLineOf(std::size_t offset) const {
    requireRange(offset, offset);
    const auto [leaf, before] = findLeaf(offset, Unit::Byte);
    const std::string_view head = std::string_view(leaf->text).substr(0, offset - before.bytes);
    return before.lineFeeds + static_cast<std::size_t>(std::ranges::count(head, '\n'));
}

bool Document::isBoundary(std::size_t offset) const {
    requireRange(offset, offset);
    if (offset == size()) {
        return true;
    }

    const auto [leaf, before] = findLeaf(offset, Unit::Byte);
    const auto byte = static_cast<unsigned char>(leaf->text[offset - before.bytes]);
    return (byte & 0xC0U) != 0x80U;
}

char32_t Document::getCodePoint(std::size_t offset) const {
    if (offset >= size() || !isBoundary(offset)) {
        throw std::invalid_argument(std::format("No character of the document starts at the offset {}.", offset));
    }

    const auto [leaf, before] = findLeaf(offset, Unit::Byte);
    std::size_t local = offset - before.bytes;
    return core::Utf8::decode(leaf->text, local);
}

std::string Document::getText() const {
    std::string text;
    appendText(0, size(), text);
    return text;
}

std::string Document::getText(std::size_t begin, std::size_t end) const {
    std::string text;
    appendText(begin, end, text);
    return text;
}

std::string Document::getLine(std::size_t line) const {
    return getText(getLineStart(line), getLineEnd(line));
}

void Document::appendText(std::size_t begin, std::size_t end, std::string& output) const {
    output.reserve(output.size() + end - std::min(begin, end));
    visitChunks(begin, end, [&output](std::string_view chunk) { output.append(chunk); });
}

// The edit erases the range and inserts the text along the paths to the leaves it touches, and every other node stays shared with this document.
Document Document::replace(std::size_t begin, std::size_t end, std::string_view text) const {
    requireRange(begin, end);
    if (!isBoundary(begin) || !isBoundary(end)) {
        throw std::invalid_argument(std::format("The range from {} to {} cuts a character of the document. Give offsets where characters start.", begin, end));
    }

    if (!core::Utf8::isValid(text)) {
        throw std::invalid_argument("The text of a document must be valid UTF-8.");
    }

    NodePointer node = root;
    if (end > begin) {
        node = erase(node, begin, end);
        if (!node) {
            node = makeLeaf({});
        }

        while (!node->isLeaf() && node->children.size() == 1) {
            node = node->children.front();
        }
    }

    if (!text.empty()) {
        node = joinLevels(insert(node, begin, text));
    }

    return Document(std::move(node));
}

Document::Summary Document::summarize(std::string_view text) noexcept {
    Summary summary{.bytes = text.size()};
    for (const char character : text) {
        const auto byte = static_cast<unsigned char>(character);
        if ((byte & 0xC0U) == 0x80U) {
            continue;
        }

        ++summary.codePoints;
        summary.utf16 += byte >= 0xF0U ? 2U : 1U;
        summary.lineFeeds += character == '\n' ? 1U : 0U;
    }

    return summary;
}

Document::NodePointer Document::makeLeaf(std::string text) {
    auto node = std::make_shared<Node>();
    node->summary = summarize(text);
    node->text = std::move(text);
    return node;
}

Document::NodePointer Document::makeInner(Nodes children) {
    auto node = std::make_shared<Node>();
    for (const NodePointer& child : children) {
        node->summary = node->summary + child->summary;
    }

    node->children = std::move(children);
    return node;
}

// Text longer than a leaf splits into leaves of nearly equal size, each cut moved back to the start of its character. The pieces aim below the largest leaf, so the bytes that the cuts move back never push a piece past it.
Document::Nodes Document::splitLeaves(std::string_view text) {
    if (text.size() <= kMaxLeaf) {
        return {makeLeaf(std::string(text))};
    }

    constexpr std::size_t kTarget = kMaxLeaf - 64;
    std::size_t pieces = (text.size() + kTarget - 1) / kTarget;
    Nodes leaves;
    leaves.reserve(pieces);
    std::size_t start = 0;
    while (pieces > 1) {
        const std::size_t remaining = text.size() - start;
        std::size_t cut = start + (remaining + pieces - 1) / pieces;
        while ((static_cast<unsigned char>(text[cut]) & 0xC0U) == 0x80U) {
            --cut;
        }

        leaves.push_back(makeLeaf(std::string(text.substr(start, cut - start))));
        start = cut;
        --pieces;
    }

    leaves.push_back(makeLeaf(std::string(text.substr(start))));
    return leaves;
}

Document::Nodes Document::groupNodes(Nodes nodes) {
    if (nodes.size() <= kMaxChildren) {
        return {makeInner(std::move(nodes))};
    }

    const std::size_t groups = (nodes.size() + kMaxChildren - 1) / kMaxChildren;
    Nodes grouped;
    grouped.reserve(groups);
    std::size_t start = 0;
    for (std::size_t group = 0; group < groups; ++group) {
        const std::size_t stop = nodes.size() * (group + 1) / groups;
        grouped.push_back(makeInner(Nodes(nodes.begin() + static_cast<std::ptrdiff_t>(start), nodes.begin() + static_cast<std::ptrdiff_t>(stop))));
        start = stop;
    }

    return grouped;
}

Document::NodePointer Document::joinLevels(Nodes nodes) {
    if (nodes.empty()) {
        return makeLeaf({});
    }

    while (nodes.size() > 1) {
        nodes = groupNodes(std::move(nodes));
    }

    return nodes.front();
}

// An insertion at the end of a child goes into that child, so text typed at the end of a chunk extends it.
Document::Nodes Document::insert(const NodePointer& node, std::size_t offset, std::string_view text) {
    if (node->isLeaf()) {
        std::string joined;
        joined.reserve(node->text.size() + text.size());
        joined.append(std::string_view(node->text).substr(0, offset));
        joined.append(text);
        joined.append(std::string_view(node->text).substr(offset));
        return splitLeaves(joined);
    }

    Nodes children;
    children.reserve(node->children.size() + 1);
    std::size_t start = 0;
    bool inserted = false;
    for (const NodePointer& child : node->children) {
        const std::size_t stop = start + child->summary.bytes;
        if (!inserted && offset <= stop) {
            Nodes replaced = insert(child, offset - start, text);
            children.insert(children.end(), replaced.begin(), replaced.end());
            inserted = true;
        } else {
            children.push_back(child);
        }

        start = stop;
    }

    return groupNodes(std::move(children));
}

// Children inside the range drop out whole, the children it cuts lose their part of it, and the nodes that end up too small join a neighbor.
Document::NodePointer Document::erase(const NodePointer& node, std::size_t begin, std::size_t end) {
    if (node->isLeaf()) {
        std::string kept;
        kept.reserve(node->text.size() - (end - begin));
        kept.append(std::string_view(node->text).substr(0, begin));
        kept.append(std::string_view(node->text).substr(end));
        return kept.empty() ? nullptr : makeLeaf(std::move(kept));
    }

    Nodes kept;
    kept.reserve(node->children.size());
    std::size_t start = 0;
    for (const NodePointer& child : node->children) {
        const std::size_t stop = start + child->summary.bytes;
        if (stop <= begin || start >= end) {
            kept.push_back(child);
        } else if (begin > start || end < stop) {
            NodePointer part = erase(child, std::max(begin, start) - start, std::min(end, stop) - start);
            if (part) {
                kept.push_back(std::move(part));
            }
        }

        start = stop;
    }

    rebalance(kept);
    return kept.empty() ? nullptr : makeInner(std::move(kept));
}

bool Document::isUnderfull(const Node& node) noexcept {
    return node.isLeaf() ? node.text.size() < kMinLeaf : node.children.size() < kMinChildren;
}

Document::Nodes Document::merge(const NodePointer& first, const NodePointer& second) {
    if (first->isLeaf()) {
        return splitLeaves(first->text + second->text);
    }

    Nodes children = first->children;
    children.insert(children.end(), second->children.begin(), second->children.end());
    return groupNodes(std::move(children));
}

// A node too small joins its next neighbor, or its previous one at the end. Two nodes that join into more than fits split again in halves that are no longer too small, so the walk moves past them.
void Document::rebalance(Nodes& nodes) {
    std::size_t index = 0;
    while (nodes.size() > 1 && index < nodes.size()) {
        if (!isUnderfull(*nodes[index])) {
            ++index;
            continue;
        }

        const std::size_t left = index + 1 < nodes.size() ? index : index - 1;
        const Nodes merged = merge(nodes[left], nodes[left + 1]);
        const auto at = nodes.begin() + static_cast<std::ptrdiff_t>(left);
        nodes.erase(at, at + 2);
        nodes.insert(nodes.begin() + static_cast<std::ptrdiff_t>(left), merged.begin(), merged.end());
        index = left;
    }
}

std::pair<const Document::Node*, Document::Summary> Document::findLeaf(std::size_t position, Unit unit) const {
    const Node* node = root.get();
    Summary before;
    while (!node->isLeaf()) {
        const Node* next = node->children.back().get();
        for (const NodePointer& child : node->children) {
            if (position < before.get(unit) + child->summary.get(unit) || child == node->children.back()) {
                next = child.get();
                break;
            }

            before = before + child->summary;
        }

        node = next;
    }

    return {node, before};
}

std::pair<const Document::Node*, Document::Summary> Document::findLineFeed(std::size_t count) const {
    const Node* node = root.get();
    Summary before;
    while (!node->isLeaf()) {
        const Node* next = node->children.back().get();
        for (const NodePointer& child : node->children) {
            if (count <= before.lineFeeds + child->summary.lineFeeds || child == node->children.back()) {
                next = child.get();
                break;
            }

            before = before + child->summary;
        }

        node = next;
    }

    return {node, before};
}

void Document::requireRange(std::size_t begin, std::size_t end) const {
    if (begin > end || end > size()) {
        throw std::out_of_range(std::format("The range from {} to {} lies outside the document of {} bytes.", begin, end, size()));
    }
}

void Document::requireLine(std::size_t line) const {
    if (line >= getLineCount()) {
        throw std::out_of_range(std::format("The line {} lies past the end of the document, which has {} lines.", line, getLineCount()));
    }
}

} // namespace haylen::text
