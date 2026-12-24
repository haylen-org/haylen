#include "haylen/text/RichTextRegistry.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "text/MarkupParser.hpp"

namespace haylen::text {

RichTextRegistry::RichTextRegistry() {
    addBuiltInEffects();
}

void RichTextRegistry::addBuiltInEffects() {
    effects.add("fade", &Effect::fade, {});
    effects.add("pulse", &Effect::pulse, {});
    effects.add("rainbow", &Effect::rainbow, {});
    effects.add("shake", &Effect::shake, {});
    effects.add("tornado", &Effect::tornado, {});
    effects.add("wave", &Effect::wave, {});
}

core::Connection RichTextRegistry::addEffect(std::string name, Effect::Function effect, core::Lifetime owner) {
    if (name.empty() || name.find_first_of(" =[]/") != std::string::npos) {
        throw std::invalid_argument("A text effect name must be a single word, not \"" + name + "\".");
    }

    if (MarkupParser::isTag(name)) {
        throw std::invalid_argument("The name \"" + name + "\" belongs to a rich text tag, so no effect can take it.");
    }

    if (std::ranges::find(kBuiltInEffects, name) != kBuiltInEffects.end()) {
        throw std::invalid_argument("The name \"" + name + "\" belongs to a built-in text effect, so no other effect can take it.");
    }

    if (!effect) {
        throw std::invalid_argument("The text effect \"" + name + "\" needs a function.");
    }

    return effects.add(std::move(name), std::move(effect), std::move(owner));
}

const Effect::Function* RichTextRegistry::findEffect(std::string_view name) const noexcept {
    return effects.find(name);
}

std::vector<std::string> RichTextRegistry::getEffectNames() const {
    std::vector<std::string> names = effects.getNames();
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

    if (icon.source.isEmpty()) {
        icon.source = {0.0F, 0.0F, icon.texture.getSize().x, icon.texture.getSize().y};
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
    addBuiltInEffects();
}

} // namespace haylen::text
