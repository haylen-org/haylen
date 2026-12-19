#pragma once

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes3d {

// Handle to the component of one type that a node holds. It reports `isValid()` while its node holds a component of its type, and every other method throws once the node is gone, with `std::logic_error`, or holds none, with `std::invalid_argument`.
class Component3D final {
  public:
    Component3D() = default;
    Component3D(Node3D owner, std::shared_ptr<const ComponentType3D> kind) noexcept : node(std::move(owner)), type(std::move(kind)) {}

    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] const Node3D& getNode() const noexcept {
        return node;
    }
    [[nodiscard]] const std::shared_ptr<const ComponentType3D>& getType() const noexcept {
        return type;
    }

    // Read and write a property of the type of the component, by its name or by the property that `ComponentType3D::getProperty` found once.
    [[nodiscard]] core::Variant get(std::string_view property) const;
    [[nodiscard]] core::Variant get(const core::TypeDescriptor::Property& property) const;
    void set(std::string_view property, const core::Variant& value);
    void set(const core::TypeDescriptor::Property& property, const core::Variant& value);

    // Returns the options that make the component again, with the JSON value of every property that its type marks to save.
    [[nodiscard]] core::Json save() const;
    void remove();

    friend bool operator==(const Component3D& lhs, const Component3D& rhs) noexcept {
        return lhs.node == rhs.node && lhs.type == rhs.type;
    }

  private:
    Node3D node;
    std::shared_ptr<const ComponentType3D> type;
};

} // namespace haylen::nodes3d
