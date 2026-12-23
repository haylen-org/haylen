#include "haylen/ui/style/ComponentStyle.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/core/EnumNames.hpp"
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

void ComponentStyle::requireKind(const KindDescriptor& kind, std::string_view path) const {
    const std::span<const std::string> known = kind.getParts();
    std::vector<std::string_view> partNames(known.begin(), known.end());
    requireProperties(node, kind, std::string(path));
    for (const auto& [name, part] : parts) {
        const std::string partPath = std::string(path) + "." + name;
        if (std::ranges::find(known, name) == known.end()) {
            throw std::invalid_argument(PropertyReader::describeProperty(partPath) + " names no part of " + PropertyReader::describeKind(kind.getName()) + ", whose parts are " + listNames(partNames) + ".");
        }

        requireProperties(part, kind, partPath);
    }
}

// The values of style properties sit in the base, in the blocks of the states and conditions and in the edges of a part, and each names a property of the kind in its type.
void ComponentStyle::requireProperties(const PartStyle& part, const KindDescriptor& kind, const std::string& path) {
    requireProperties(part.getBase(), kind, path);
    for (const PartStyle::Block& block : part.getBlocks()) {
        requireProperties(block.second, kind, path + "." + block.first.getName());
    }

    for (const PartStyle::Edge edge : {PartStyle::Edge::Appear, PartStyle::Edge::Disappear}) {
        if (const StyleBlock* values = part.findEdge(edge)) {
            requireProperties(*values, kind, path + "." + std::string(core::EnumNames<PartStyle::Edge>::name(edge)));
        }
    }
}

// The transitions of a block name the style properties of the kind they move as its values do.
void ComponentStyle::requireProperties(const StyleBlock& block, const KindDescriptor& kind, const std::string& path) {
    const std::span<const StyleProperty> declared = kind.getStyleProperties();
    for (const auto& [name, value] : block.properties) {
        const std::size_t index = requireStyleProperty(kind, name, path + ".properties." + name);
        const bool color = std::holds_alternative<Style::Color>(value);
        if (color != declared[index].isColor()) {
            throw std::invalid_argument(PropertyReader::describeProperty(path + ".properties." + name) + " takes " + (declared[index].isColor() ? "a color" : "a number") + ", as the style property \"" + name + "\" of " + PropertyReader::describeKind(kind.getName()) + " does.");
        }
    }

    for (const MotionStyle::PropertyTransition& transition : block.motion.styleProperties) {
        requireStyleProperty(kind, transition.first, path + ".transitions." + transition.first);
    }
}

std::size_t ComponentStyle::requireStyleProperty(const KindDescriptor& kind, std::string_view name, const std::string& path) {
    const std::span<const StyleProperty> declared = kind.getStyleProperties();
    if (const std::optional<std::size_t> index = kind.findStyleProperty(name)) {
        return *index;
    }

    if (declared.empty()) {
        throw std::invalid_argument(PropertyReader::describeProperty(path) + " names no style property of " + PropertyReader::describeKind(kind.getName()) + ", which declares none.");
    }

    std::vector<std::string_view> names;
    for (const StyleProperty& property : declared) {
        names.emplace_back(property.name);
    }

    throw std::invalid_argument(PropertyReader::describeProperty(path) + " names no style property of " + PropertyReader::describeKind(kind.getName()) + ", whose style properties are " + listNames(names) + ".");
}

std::string ComponentStyle::listNames(std::span<const std::string_view> names) {
    std::string list;
    for (std::size_t index = 0; index < names.size(); ++index) {
        list += index == 0 ? "" : (index + 1 == names.size() ? " and " : ", ");
        list += "\"" + std::string(names[index]) + "\"";
    }

    return list;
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

    // A length that names a token of the theme holds no value of its own until the style resolves, so its token tells the change.
    const auto lengths = std::span(a.tokens).first(static_cast<std::size_t>(BoxStyle::Slot::RadiusTopStart));
    const bool named = std::equal(lengths.begin(), lengths.end(), b.tokens.begin());
    return sized && bordered && text && named && a.padding == b.padding && a.margin == b.margin;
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
