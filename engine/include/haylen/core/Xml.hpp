#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::core {

// Reads and writes XML as a tree of plain nodes, for the files and the answers of services that use it, such as feeds, maps and settings of other programs. Both functions run on any thread. The reader loads nothing that a document names, such as an entity or a file beside it.
class Xml final {
  public:
    struct Attribute {
        std::string name;
        std::string value;

        friend bool operator==(const Attribute&, const Attribute&) = default;
    };

    // One element. A `text` joins the text directly inside the element, and is empty for an element without any.
    struct Node {
        std::string name;
        std::vector<Attribute> attributes{};
        std::vector<Node> children{};
        std::optional<std::string> text{};

        // Returns the value of the attribute with the name, or none.
        [[nodiscard]] const std::string* findAttribute(std::string_view wanted) const noexcept;

        // Returns the first child with the name, or none.
        [[nodiscard]] const Node* findChild(std::string_view wanted) const noexcept;

        friend bool operator==(const Node&, const Node&) = default;
    };

    // How deep the elements of a document may nest.
    static constexpr int kMaxDepth = 256;

    // Returns the root element of a document. Throws `std::runtime_error` for a text that is not valid XML and for elements that nest deeper than `kMaxDepth`.
    [[nodiscard]] static Node parse(std::string_view text);

    // Writes the element and all under it, on one line or, with an indent, on lines that take that many spaces more at each level. Throws `std::runtime_error` for a name that XML does not allow, an attribute that repeats, a text that is not valid UTF-8 and elements that nest deeper than `kMaxDepth`.
    [[nodiscard]] static std::string write(const Node& root, int indent = 0);

  private:
    // The document that reads and writes the nodes.
    struct Document;
};

} // namespace haylen::core
