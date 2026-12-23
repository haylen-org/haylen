#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// What a behavior graph acts on, which the owner of a player implements: the object model of a placed model by its JSON pointers, the tree of its nodes, its animations, and the events and messages that the graph sends out.
class BehaviorTarget3D {
  public:
    // A property that a pointer names, known by an id of the target that stays the same for one pointer.
    struct Property {
        std::uint64_t id = 0;
        BehaviorValue3D::Type type = BehaviorValue3D::Type::Float;
        bool writable = false;

        // Whether the four numbers of the property are a rotation, which moves along the shorter arc.
        bool rotation = false;
    };

    // The times of the first and the last key of an animation, in seconds.
    struct AnimationRange {
        double start = 0.0;
        double end = 0.0;
    };

    BehaviorTarget3D() = default;
    BehaviorTarget3D(const BehaviorTarget3D&) = delete;
    BehaviorTarget3D& operator=(const BehaviorTarget3D&) = delete;
    virtual ~BehaviorTarget3D() = default;

    // The property that a pointer names, or none for a pointer that names nothing of the model.
    [[nodiscard]] virtual std::optional<Property> findProperty(std::string_view pointer) = 0;
    [[nodiscard]] virtual BehaviorValue3D getProperty(const Property& property) = 0;

    // Takes a value of the type of the property, for a property that is writable.
    virtual void setProperty(const Property& property, const BehaviorValue3D& value) = 0;

    // The count of the nodes of the file and the node that holds one, or none for a root.
    [[nodiscard]] virtual std::size_t getNodeCount() const = 0;
    [[nodiscard]] virtual std::optional<std::size_t> getParent(std::size_t node) const = 0;

    [[nodiscard]] virtual std::size_t getAnimationCount() const = 0;
    [[nodiscard]] virtual AnimationRange getAnimationRange(std::size_t animation) const = 0;

    // Gives every property that an animation moves its value at a time between 0 and the end of the animation.
    virtual void applyAnimation(std::size_t animation, double time) = 0;

    // Hears an event that the graph sent, by its place among the events of the graph with the values of its sockets in their order.
    virtual void sendEvent(std::size_t event, std::span<const BehaviorValue3D> values) = 0;

    // Hears a message of the graph with the severity that its author gave it.
    virtual void logMessage(std::int32_t severity, std::string_view message) = 0;
};

} // namespace haylen::nodes3d
