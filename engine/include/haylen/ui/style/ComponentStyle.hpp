#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

class KindDescriptor;

// The style of a node: the values of the node and of each part that its kind names, such as the `track` and the `knob` of a slider, each with the blocks of its states and conditions, and the theme roles that the node and every node inside it read, its `colors`, `metrics`, `fonts`, `surfaces` and `sounds`. The node's `style`, a component style of a theme, a variant and a class are each one, and a node resolves its look from all of them in that order.
class ComponentStyle final {
  public:
    using Part = std::pair<std::string, PartStyle>;

    // Reads a style table at the path of the property that holds it, such as `button.style`, which starts its errors. A key of the table is a value, such as `background`, a state or condition, or states and conditions joined by dots, whose table holds the values of that case, a part whose table holds its values and blocks, or a section of theme roles.
    [[nodiscard]] static ComponentStyle fromJson(const core::Json& value, std::string_view path);

    // Throws for a part that the kind does not name and for a value of `properties` that names no style property of the kind or holds a value of another type, with the path of the style.
    void requireKind(const KindDescriptor& kind, std::string_view path) const;

    [[nodiscard]] PartStyle& getNode() noexcept {
        return node;
    }
    [[nodiscard]] const PartStyle& getNode() const noexcept {
        return node;
    }

    // Returns the style of a part, which joins the style the first time.
    PartStyle& getPart(std::string_view name);
    [[nodiscard]] const PartStyle* findPart(std::string_view name) const noexcept;
    [[nodiscard]] const std::vector<Part>& getParts() const noexcept {
        return parts;
    }

    // The theme roles that the node and the nodes inside it read, or null when the style sets none.
    [[nodiscard]] const std::shared_ptr<const Style>& getRoles() const noexcept {
        return roles;
    }
    void setRoles(std::shared_ptr<const Style> value) noexcept {
        roles = std::move(value);
    }

    // The table the style was read from, which reads back into the same style, and null for a style built in C++.
    [[nodiscard]] const core::Json& getDefinition() const noexcept {
        return definition;
    }

    // Every state and condition that a block of the node or of a part names.
    [[nodiscard]] StyleKey getKeys() const noexcept;

    // What changes between the values for two keys in the node and its parts.
    [[nodiscard]] std::uint8_t getReach(StyleKey from, StyleKey to) const noexcept;

    // What a node whose style changes from one to the other works out again: its paint when only paint values change, and its layout when a value that takes room changes, such as a padding, a border width, the size of its text or its theme roles.
    [[nodiscard]] static Invalidation compare(const ComponentStyle* from, const ComponentStyle* to);

    [[nodiscard]] bool isEmpty() const noexcept {
        return node.isEmpty() && parts.empty() && roles == nullptr;
    }

  private:
    static void requireProperties(const PartStyle& part, const KindDescriptor& kind, const std::string& path);
    static void requireProperties(const StyleBlock& block, const KindDescriptor& kind, const std::string& path);
    static std::size_t requireStyleProperty(const KindDescriptor& kind, std::string_view name, const std::string& path);
    [[nodiscard]] static std::string listNames(std::span<const std::string_view> names);
    [[nodiscard]] static bool hasLayoutValues(const PartStyle& part) noexcept;
    [[nodiscard]] static bool hasLayoutChange(const PartStyle* from, const PartStyle* to) noexcept;
    [[nodiscard]] static bool isSameLayout(const StyleBlock& first, const StyleBlock& second) noexcept;
    [[nodiscard]] static std::optional<float> getWidth(const std::optional<BorderSide>& side) noexcept;

    PartStyle node;
    std::vector<Part> parts;
    std::shared_ptr<const Style> roles;
    core::Json definition;
};

} // namespace haylen::ui
