#include "haylen/text/FontLibrary.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::text {

void FontLibrary::setBuiltInFonts(BuiltInMaker maker) {
    makeBuiltIn = std::move(maker);
    systemFonts = std::make_shared<SystemFonts>();
    const std::shared_ptr<Font> monospace = makeBuiltIn(BuiltIn::Monospace, typesetter);
    defaultFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = makeBuiltIn(BuiltIn::Regular, typesetter), .mono = monospace, .systemFonts = systemFonts});
    monospaceFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = monospace, .systemFonts = systemFonts});
    ++builtInRevision;
}

void FontLibrary::clear() {
    families.clear();
    makeBuiltIn = nullptr;
    defaultFamily.reset();
    monospaceFamily.reset();
    engineFamily.reset();
    engineMonospaceFamily.reset();
    systemFonts.reset();
    ++builtInRevision;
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

std::shared_ptr<FontFamily> FontLibrary::getDefaultFamily() {
    return findFamily(kDefaultName);
}

std::shared_ptr<FontFamily> FontLibrary::getMonospaceFamily() {
    return findFamily(kMonospaceName);
}

std::shared_ptr<FontFamily> FontLibrary::getEngineFamily() {
    return findFamily(kEngineName);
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
    engineMonospaceFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = monospace, .systemFonts = systemFonts, .pluginShapers = false});
    engineFamily = std::make_shared<FontFamily>(FontFamily::Faces{.regular = makeBuiltIn(BuiltIn::Regular, nullptr), .mono = monospace, .systemFonts = systemFonts, .pluginShapers = false});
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

    return families.add(std::move(name), std::move(family), std::move(owner));
}

std::shared_ptr<FontFamily> FontLibrary::findFamily(std::string_view name) {
    if (name == kEngineName || name == kEngineMonospaceName) {
        makeEngineFamilies();
        return name == kEngineName ? engineFamily : engineMonospaceFamily;
    }

    if (const std::shared_ptr<FontFamily>* family = families.find(name)) {
        return *family;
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
    std::vector<std::string> names{std::string(kDefaultName), std::string(kMonospaceName)};
    for (std::string& name : families.getNames()) {
        if (name != kDefaultName && name != kMonospaceName) {
            names.push_back(std::move(name));
        }
    }

    return names;
}

std::uint64_t FontLibrary::getRevision() {
    return builtInRevision + families.getRevision();
}

} // namespace haylen::text
