#pragma once

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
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

    // Calls the slot with the value of each event of the name that the component tells, whatever its type is, until the component leaves its node: a map of the fields of the event, or null for an event without any. The types of the engine offer the same events with typed values through their handles, such as `physics3d::BodyEvents3D`. Throws `std::invalid_argument` for a name that the component does not tell.
    core::Connection on(std::string_view event, ComponentEvents::Slot slot, ComponentEvents::Options options = {}) const;

    friend bool operator==(const Component& lhs, const Component& rhs) noexcept {
        return lhs.node == rhs.node && lhs.type == rhs.type;
    }

  private:
    Node node;
    std::shared_ptr<const ComponentType> type;
};

} // namespace haylen::nodes
