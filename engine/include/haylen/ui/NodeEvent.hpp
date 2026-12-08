#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <typeinfo>

#include "haylen/core/TypeDescriptor.hpp"

namespace haylen::ui {

// An event that a node reported, such as the `Button::Clicked` of a button: the id of the node, the name that Lua hears it by, such as `click`, its value, whose type the type registry describes, and, for an event of a node inside a collection cell, the cell it came from.
class NodeEvent final {
  public:
    // The cell of a collection that the node which reported the event draws in, where the event of the node reaches the collection.
    struct Cell {
        // The id of the node in the template of the cell, such as `buy`.
        std::string part;

        // The item that the cell shows and its place, which a cell without an item, such as the header of a section, leaves empty.
        std::string item;
        std::optional<std::size_t> index;

        // The type of the cell, which names its template.
        std::string type;
    };

    [[nodiscard]] const std::string& getId() const noexcept {
        return id;
    }
    [[nodiscard]] std::string_view getName() const noexcept {
        return name;
    }
    [[nodiscard]] const core::TypeDescriptor& getType() const noexcept {
        return *type;
    }
    [[nodiscard]] const void* getValue() const noexcept {
        return value;
    }

    // The cell the event came from, or null for an event of a node outside the cells of a collection.
    [[nodiscard]] const Cell* getCell() const noexcept {
        return hasCell ? &cell : nullptr;
    }

    // Whether the event is of the type `T`, such as `Slider::Changed`.
    template <typename T> [[nodiscard]] bool is() const noexcept {
        return *type->getType() == typeid(T);
    }

    // The value of the event when it is of the type `T`, or null.
    template <typename T> [[nodiscard]] const T* as() const noexcept {
        return is<T>() ? static_cast<const T*>(value) : nullptr;
    }

  private:
    friend class EventQueue;

    std::string id;
    std::string_view name;
    const core::TypeDescriptor* type = nullptr;
    const void* value = nullptr;
    Cell cell;
    bool hasCell = false;
};

} // namespace haylen::ui
