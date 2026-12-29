#include "haylen/text/RichTextRegistry.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/BuiltInName.hpp"
#include "text/MarkupParser.hpp"

namespace haylen::text {

RichTextRegistry::RichTextRegistry() : builtInEffects{{"fade", &Effect::fade}, {"pulse", &Effect::pulse}, {"rainbow", &Effect::rainbow}, {"shake", &Effect::shake}, {"tornado", &Effect::tornado}, {"wave", &Effect::wave}} {}

core::Connection RichTextRegistry::addEffect(std::string name, Effect::Function effect, core::Lifetime owner) {
    if (name.empty() || name.find_first_of(" \t\r\n=[]/") != std::string::npos) {
        throw std::invalid_argument("A text effect name must be a single word, not \"" + name + "\".");
    }

    if (MarkupParser::isTag(name)) {
        throw std::invalid_argument("The name \"" + name + "\" belongs to a rich text tag, so no effect can take it.");
    }

    core::BuiltInName::refuse(name);
    if (!effect) {
        throw std::invalid_argument("The text effect \"" + name + "\" needs a function.");
    }

    return effects.add(std::move(name), std::move(effect), std::move(owner));
}

const Effect::Function* RichTextRegistry::findEffect(std::string_view name) const noexcept {
    const std::optional<std::string_view> full = core::BuiltInName::read(name);
    if (const Effect::Function* added = full ? nullptr : effects.find(name)) {
        return added;
    }

    const auto found = builtInEffects.find(full.value_or(name));
    return found != builtInEffects.end() ? &found->second : nullptr;
}

std::vector<std::string> RichTextRegistry::getEffectNames() const {
    std::vector<std::string> names = effects.getNames();
    for (const auto& [name, effect] : builtInEffects) {
        names.push_back(effects.find(name) != nullptr ? core::BuiltInName::write(name) : name);
    }

    std::ranges::sort(names);
    return names;
}

std::uint64_t RichTextRegistry::getEffectRevision() {
    return effects.getRevision();
}

core::Connection RichTextRegistry::addIcon(std::string name, Icon icon, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A text icon needs a name.");
    }

    if (!icon.texture.isValid()) {
        throw std::invalid_argument("The text icon \"" + name + "\" needs a texture.");
    }

    const auto& [x, y, width, height] = icon.source;
    const bool finite = std::isfinite(x) && std::isfinite(y) && std::isfinite(width) && std::isfinite(height) && icon.size.isFinite();
    if (!finite || width < 0.0F || height < 0.0F || icon.size.x < 0.0F || icon.size.y < 0.0F) {
        throw std::invalid_argument("The text icon \"" + name + "\" needs a source and a size of finite numbers whose sides are not negative.");
    }

    if (icon.source.isEmpty()) {
        icon.source = {0.0F, 0.0F, icon.texture.getSize().x, icon.texture.getSize().y};
    }

    // An icon with one side alone keeps the shape of its region.
    if (icon.size.x > 0.0F && icon.size.y == 0.0F) {
        icon.size.y = icon.size.x * icon.source.height / icon.source.width;
    } else if (icon.size.y > 0.0F && icon.size.x == 0.0F) {
        icon.size.x = icon.size.y * icon.source.width / icon.source.height;
    }

    return icons.add(std::move(name), std::move(icon), std::move(owner));
}

const RichTextRegistry::Icon* RichTextRegistry::findIcon(std::string_view name) const noexcept {
    return icons.find(name);
}

std::uint64_t RichTextRegistry::getIconRevision() {
    return icons.getRevision();
}

void RichTextRegistry::clear() {
    effects.clear();
    icons.clear();
}

} // namespace haylen::text
