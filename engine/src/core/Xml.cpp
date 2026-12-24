#include "haylen/core/Xml.hpp"

#include <algorithm>
#include <utility>

#include "varn/xml/XmlDocument.h"

namespace haylen::core {

// The document is the one of Varn, which the scripts of an app read and write too.
struct Xml::Document {
    using Element = varn::xml::XmlDocument::Node;

    static_assert(kMaxDepth == varn::xml::XmlDocument::kMaxDepth);

    static Node open(Element element) {
        Node node{.name = std::move(element.name), .text = std::move(element.text)};
        node.attributes.reserve(element.attributes.size());
        for (varn::xml::XmlDocument::Attribute& attribute : element.attributes) {
            node.attributes.push_back({.name = std::move(attribute.name), .value = std::move(attribute.value)});
        }

        node.children.reserve(element.children.size());
        for (Element& child : element.children) {
            node.children.push_back(open(std::move(child)));
        }

        return node;
    }

    // An element below the deepest level stays without children, since the writer refuses the document for it.
    static Element close(const Node& node, int depth) {
        Element element{.name = node.name, .attributes = {}, .children = {}, .text = node.text};
        element.attributes.reserve(node.attributes.size());
        for (const Attribute& attribute : node.attributes) {
            element.attributes.push_back({.name = attribute.name, .value = attribute.value});
        }

        if (depth > kMaxDepth) {
            return element;
        }

        element.children.reserve(node.children.size());
        for (const Node& child : node.children) {
            element.children.push_back(close(child, depth + 1));
        }

        return element;
    }
};

const std::string* Xml::Node::findAttribute(std::string_view wanted) const noexcept {
    const auto found = std::ranges::find(attributes, wanted, &Attribute::name);
    return found != attributes.end() ? &found->value : nullptr;
}

const Xml::Node* Xml::Node::findChild(std::string_view wanted) const noexcept {
    const auto found = std::ranges::find(children, wanted, &Node::name);
    return found != children.end() ? &*found : nullptr;
}

Xml::Node Xml::parse(std::string_view text) {
    return Document::open(varn::xml::XmlDocument::parse(text));
}

std::string Xml::write(const Node& root, int indent) {
    return varn::xml::XmlDocument::write(Document::close(root, 1), indent);
}

} // namespace haylen::core
