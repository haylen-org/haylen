#pragma once

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

// Handle to the component of one type that a node holds. It reports `isValid()` while its node holds a component of its type, and every other method throws once the node is gone, with `std::logic_error`, or holds none, with `std::invalid_argument`.
class Component final {
  public:
    Component() = default;
    Component(Node owner, std::shared_ptr<const ComponentType> kind) noexcept : node(std::move(owner)), type(std::move(kind)) {}

    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] const Node& getNode() const noexcept {
        return node;
    }
    [[nodiscard]] const std::shared_ptr<const ComponentType>& getType() const noexcept {
        return type;
    }

    // Reads and writes a property of the values of the component, which its type describes.
    [[nodiscard]] core::Variant get(std::string_view property) const;
    void set(std::string_view property, const core::Variant& value);

    // Returns the options of the component, the values of its properties marked `serialize`.
    [[nodiscard]] core::Json save() const;
    void remove();

    friend bool operator==(const Component& lhs, const Component& rhs) noexcept {
        return lhs.node == rhs.node && lhs.type == rhs.type;
    }

  private:
    Node node;
    std::shared_ptr<const ComponentType> type;
};

} // namespace haylen::nodes
