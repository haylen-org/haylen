#include "haylen/text/FontLibrary.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace haylen::text {

void FontLibrary::setBuiltInFonts(BuiltInMaker maker) {
    makeBuiltIn = std::move(maker);
    systemFonts = std::make_shared<SystemFonts>();
    const std::shared_ptr<Font> monospace = makeBuiltIn(BuiltIn::Monospace, typesetter);
    defaultFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = makeBuiltIn(BuiltIn::Regular, typesetter), .mono = monospace, .systemFonts = systemFonts});
    monospaceFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = monospace, .systemFonts = systemFonts});
    ++revision;
}

void FontLibrary::clear() {
    entries.clear();
    makeBuiltIn = nullptr;
    defaultFamily.reset();
    monospaceFamily.reset();
    engineFamily.reset();
    engineMonospaceFamily.reset();
    systemFonts.reset();
    ++revision;
}

std::shared_ptr<Font> FontLibrary::getRegular(const std::shared_ptr<FontFamily>& family) {
    return family ? family->getFaces().regular : nullptr;
}

std::shared_ptr<Font> FontLibrary::getDefaultFont() {
    return getRegular(getDefaultFamily());
}

std::shared_ptr<Font> FontLibrary::getMonospaceFont() {
    return getRegular(getMonospaceFamily());
}

std::shared_ptr<Font> FontLibrary::getEngineFont() {
    return getRegular(findFamily(kEngineName));
}

std::shared_ptr<FontFamily> FontLibrary::getDefaultFamily() {
    return findFamily(kDefaultName);
}

std::shared_ptr<FontFamily> FontLibrary::getMonospaceFamily() {
    return findFamily(kMonospaceName);
}

std::shared_ptr<FontFamily> FontLibrary::findBuiltInDefault() {
    if (!defaultFamily) {
        return nullptr;
    }

    const std::shared_ptr<Font> mono = getMonospaceFont();
    if (defaultFamily->getFaces().mono != mono) {
        defaultFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = defaultFamily->getFaces().regular, .mono = mono, .systemFonts = systemFonts});
    }

    return defaultFamily;
}

void FontLibrary::makeEngineFamilies() {
    if (engineFamily || !makeBuiltIn) {
        return;
    }

    const std::shared_ptr<Font> monospace = makeBuiltIn(BuiltIn::Monospace, nullptr);
    engineMonospaceFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = monospace, .systemFonts = systemFonts});
    engineFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = makeBuiltIn(BuiltIn::Regular, nullptr), .mono = monospace, .systemFonts = systemFonts});
}

core::Connection FontLibrary::addFamily(std::string name, std::shared_ptr<FontFamily> family, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A font family needs a name.");
    }

    if (name == kEngineName || name == kEngineMonospaceName) {
        throw std::invalid_argument("The font family name \"" + name + "\" belongs to the engine. Add the family under another name, or under \"default\" or \"monospace\" to replace the fonts of the app.");
    }

    if (!family || !family->getFaces().regular) {
        throw std::invalid_argument("The font family \"" + name + "\" needs a regular face.");
    }

    auto entry = std::make_shared<Entry>();
    entry->library = this;
    entry->name = std::move(name);
    entry->family = std::move(family);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    ++revision;
    return core::Connection(entry);
}

std::shared_ptr<FontFamily> FontLibrary::findFamily(std::string_view name) {
    if (name == kEngineName || name == kEngineMonospaceName) {
        makeEngineFamilies();
        return name == kEngineName ? engineFamily : engineMonospaceFamily;
    }

    removeEnded();
    for (std::size_t index = entries.size(); index > 0; --index) {
        const Entry& entry = *entries[index - 1];
        if (entry.name == name && !entry.isBlocked()) {
            return entry.family;
        }
    }

    if (name == kDefaultName) {
        return findBuiltInDefault();
    }

    if (name == kMonospaceName) {
        return monospaceFamily;
    }

    return nullptr;
}

std::vector<std::string> FontLibrary::getFamilyNames() {
    removeEnded();
    std::vector<std::string> names{std::string(kDefaultName), std::string(kMonospaceName)};
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (std::ranges::find(names, entry->name) == names.end()) {
            names.push_back(entry->name);
        }
    }

    return names;
}

std::uint64_t FontLibrary::getRevision() {
    removeEnded();
    return revision;
}

void FontLibrary::Entry::disconnect() {
    if (connected) {
        connected = false;
        ++library->revision;
    }
}

void FontLibrary::Entry::setBlocked(bool value) {
    if (blocked != value) {
        blocked = value;
        ++library->revision;
    }
}

// A disconnected family counted its revision as it disconnected, and a family whose owner ended counts it here.
void FontLibrary::removeEnded() {
    const std::size_t ended = static_cast<std::size_t>(std::ranges::count_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->connected && entry->owner.isEnded(); }));
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
    revision += ended;
}

} // namespace haylen::text
