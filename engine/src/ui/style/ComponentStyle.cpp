#include "haylen/ui/style/ComponentStyle.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "ui/style/StyleReader.hpp"

namespace haylen::ui {

ComponentStyle ComponentStyle::fromJson(const core::Json& value, std::string_view path) {
    ComponentStyle style;
    StyleReader::read(value, path, style);
    style.definition = value;
    return style;
}

void ComponentStyle::requireParts(const KindDescriptor& kind, std::string_view path) const {
    const std::span<const std::string> known = kind.getParts();
    for (const auto& [name, part] : parts) {
        if (std::ranges::find(known, name) != known.end()) {
            continue;
        }

        std::string list;
        for (std::size_t index = 0; index < known.size(); ++index) {
            list += index == 0 ? "" : (index + 1 == known.size() ? " and " : ", ");
            list += "\"" + known[index] + "\"";
        }

        throw std::invalid_argument(PropertyReader::describeProperty(std::string(path) + "." + name) + " names no part of " + PropertyReader::describeKind(kind.getName()) + ", whose parts are " + list + ".");
    }
}

PartStyle& ComponentStyle::getPart(std::string_view name) {
    const auto found = std::ranges::find(parts, name, &Part::first);
    if (found != parts.end()) {
        return found->second;
    }

    return parts.emplace_back(std::string(name), PartStyle{}).second;
}

const PartStyle* ComponentStyle::findPart(std::string_view name) const noexcept {
    const auto found = std::ranges::find(parts, name, &Part::first);
    return found != parts.end() ? &found->second : nullptr;
}

StyleKey ComponentStyle::getKeys() const noexcept {
    StyleKey keys = node.getKeys();
    for (const auto& [name, part] : parts) {
        keys |= part.getKeys();
    }

    return keys;
}

std::uint8_t ComponentStyle::getReach(StyleKey from, StyleKey to) const noexcept {
    std::uint8_t reach = node.getReach(from, to);
    for (const auto& [name, part] : parts) {
        reach |= part.getReach(from, to);
    }

    return reach;
}

bool ComponentStyle::hasLayoutValues(const PartStyle& part) noexcept {
    const bool base = (part.getBase().getReach() & StyleBlock::kReachLayout) != 0;
    return base || std::ranges::any_of(part.getBlocks(), [](const PartStyle::Block& block) { return (block.second.getReach() & StyleBlock::kReachLayout) != 0; });
}

std::optional<float> ComponentStyle::getWidth(const std::optional<BorderSide>& side) noexcept {
    return side ? std::optional(side->width) : std::nullopt;
}

bool ComponentStyle::isSameLayout(const StyleBlock& first, const StyleBlock& second) noexcept {
    const BoxStyle& a = first.box;
    const BoxStyle& b = second.box;
    const bool sized = a.width == b.width && a.height == b.height && a.minWidth == b.minWidth && a.maxWidth == b.maxWidth && a.minHeight == b.minHeight && a.maxHeight == b.maxHeight;
    const bool bordered = getWidth(a.border.top) == getWidth(b.border.top) && getWidth(a.border.end) == getWidth(b.border.end) && getWidth(a.border.bottom) == getWidth(b.border.bottom) && getWidth(a.border.start) == getWidth(b.border.start);
    const bool text = first.text.font == second.text.font && first.text.size == second.text.size && first.text.bold == second.text.bold && first.text.italic == second.text.italic;
    return sized && bordered && text && a.padding == b.padding && a.margin == b.margin;
}

// The values that take room are compared one part at a time, so a style whose colors alone change repaints without laying anything out.
bool ComponentStyle::hasLayoutChange(const PartStyle* from, const PartStyle* to) noexcept {
    if (from == nullptr || to == nullptr) {
        const PartStyle* present = from != nullptr ? from : to;
        return present != nullptr && hasLayoutValues(*present);
    }

    if (from->getBlocks().size() != to->getBlocks().size()) {
        return hasLayoutValues(*from) || hasLayoutValues(*to);
    }

    if (!isSameLayout(from->getBase(), to->getBase())) {
        return true;
    }

    for (std::size_t index = 0; index < from->getBlocks().size(); ++index) {
        const PartStyle::Block& first = from->getBlocks()[index];
        const PartStyle::Block& second = to->getBlocks()[index];
        if (first.first != second.first || !isSameLayout(first.second, second.second)) {
            return true;
        }
    }

    return false;
}

Invalidation ComponentStyle::compare(const ComponentStyle* from, const ComponentStyle* to) {
    const Style* fromRoles = from != nullptr ? from->roles.get() : nullptr;
    const Style* toRoles = to != nullptr ? to->roles.get() : nullptr;
    const bool sameRoles = (fromRoles == nullptr && toRoles == nullptr) || (fromRoles != nullptr && toRoles != nullptr && fromRoles->getDefinition() == toRoles->getDefinition());
    if (!sameRoles) {
        return Invalidation::kStyle;
    }

    bool layout = hasLayoutChange(from != nullptr ? &from->node : nullptr, to != nullptr ? &to->node : nullptr);
    if (from != nullptr) {
        for (const auto& [name, part] : from->parts) {
            layout = layout || hasLayoutChange(&part, to != nullptr ? to->findPart(name) : nullptr);
        }
    }

    if (to != nullptr) {
        for (const auto& [name, part] : to->parts) {
            layout = layout || (from == nullptr || from->findPart(name) == nullptr ? hasLayoutValues(part) : false);
        }
    }

    return layout ? Invalidation::kLayout : Invalidation::kPaint;
}

} // namespace haylen::ui
