#include "haylen/text/RichTextRegistry.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "text/MarkupParser.hpp"

namespace haylen::text {

RichTextRegistry::RichTextRegistry() {
    addBuiltInEffects();
}

void RichTextRegistry::addBuiltInEffects() {
    effects.insert_or_assign("wave", &Effect::wave);
    effects.insert_or_assign("shake", &Effect::shake);
    effects.insert_or_assign("tornado", &Effect::tornado);
    effects.insert_or_assign("fade", &Effect::fade);
    effects.insert_or_assign("rainbow", &Effect::rainbow);
    effects.insert_or_assign("pulse", &Effect::pulse);
}

core::Connection RichTextRegistry::addEffect(std::string name, Effect::Function effect, core::Lifetime owner) {
    if (name.empty() || name.find_first_of(" =[]/") != std::string::npos) {
        throw std::invalid_argument("A text effect name must be a single word, not \"" + name + "\".");
    }

    if (MarkupParser::isTag(name)) {
        throw std::invalid_argument("The name \"" + name + "\" belongs to a rich text tag, so no effect can take it.");
    }

    if (std::find(kBuiltInEffects.begin(), kBuiltInEffects.end(), name) != kBuiltInEffects.end()) {
        throw std::invalid_argument("The name \"" + name + "\" belongs to a built-in text effect, so no other effect can take it.");
    }

    if (!effect) {
        throw std::invalid_argument("The text effect \"" + name + "\" needs a function.");
    }

    // The effects whose owner ended leave first, so their names are free again.
    std::vector<std::shared_ptr<EffectEntry>> ended;
    for (const auto& [registered, entry] : registrations) {
        if (entry->owner.isEnded()) {
            ended.push_back(entry);
        }
    }

    for (const std::shared_ptr<EffectEntry>& entry : ended) {
        entry->disconnect();
    }

    auto entry = std::make_shared<EffectEntry>();
    entry->registry = this;
    entry->name = name;
    entry->effect = std::move(effect);
    entry->owner = std::move(owner);

    std::shared_ptr<EffectEntry>& registered = registrations[name];
    if (registered) {
        registered->registry = nullptr;
    }

    registered = entry;
    // clang-format off
    effects.insert_or_assign(std::move(name), [running = std::shared_ptr<const EffectEntry>(entry)](const Effect::Run& run, const Effect::Parameters& parameters) {
        if (!running->blocked && !running->owner.isEnded()) {
            running->effect(run, parameters);
        }
    });
    // clang-format on
    return core::Connection(entry);
}

void RichTextRegistry::EffectEntry::disconnect() {
    if (registry == nullptr) {
        return;
    }

    const auto found = registry->registrations.find(name);
    if (found != registry->registrations.end() && found->second.get() == this) {
        registry->effects.erase(name);
        registry->registrations.erase(found);
    }

    registry = nullptr;
}

const Effect::Function* RichTextRegistry::findEffect(std::string_view name) const noexcept {
    const auto found = effects.find(name);
    return found != effects.end() && !isEnded(name) ? &found->second : nullptr;
}

std::vector<std::string> RichTextRegistry::getEffectNames() const {
    std::vector<std::string> names;
    for (const auto& [name, effect] : effects) {
        if (!isEnded(name)) {
            names.push_back(name);
        }
    }

    return names;
}

bool RichTextRegistry::isEnded(std::string_view name) const noexcept {
    const auto found = registrations.find(name);
    return found != registrations.end() && found->second->owner.isEnded();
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

    auto entry = std::make_shared<IconEntry>();
    entry->registry = this;
    entry->name = std::move(name);
    entry->icon = std::move(icon);
    entry->owner = std::move(owner);
    icons.push_back(entry);
    ++iconRevision;
    return core::Connection(entry);
}

const RichTextRegistry::Icon* RichTextRegistry::findIcon(std::string_view name) const noexcept {
    for (std::size_t index = icons.size(); index > 0; --index) {
        const IconEntry& entry = *icons[index - 1];
        if (entry.name == name && entry.isConnected() && !entry.isBlocked()) {
            return &entry.icon;
        }
    }

    return nullptr;
}

std::uint64_t RichTextRegistry::getIconRevision() {
    removeEndedIcons();
    return iconRevision;
}

void RichTextRegistry::IconEntry::disconnect() {
    if (connected) {
        connected = false;
        ++registry->iconRevision;
    }
}

void RichTextRegistry::IconEntry::setBlocked(bool value) {
    if (blocked != value) {
        blocked = value;
        ++registry->iconRevision;
    }
}

// A disconnected icon counted its revision as it disconnected, and an icon whose owner ended counts it here.
void RichTextRegistry::removeEndedIcons() {
    const auto ended = static_cast<std::size_t>(std::ranges::count_if(icons, [](const std::shared_ptr<IconEntry>& entry) { return entry->connected && entry->owner.isEnded(); }));
    std::erase_if(icons, [](const std::shared_ptr<IconEntry>& entry) { return !entry->isConnected(); });
    iconRevision += ended;
}

void RichTextRegistry::clear() {
    for (const auto& [name, entry] : registrations) {
        entry->registry = nullptr;
    }

    registrations.clear();
    effects.clear();
    icons.clear();
    ++iconRevision;
    addBuiltInEffects();
}

} // namespace haylen::text
