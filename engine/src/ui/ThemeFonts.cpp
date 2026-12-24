#include "ui/ThemeFonts.hpp"

#include <algorithm>
#include <utility>

namespace haylen::ui {

// The theme and the owner of its families live and end together, whoever holds the theme.
std::shared_ptr<const Theme> ThemeFonts::bring(text::FontLibrary& library, Theme theme, const Loader& load) {
    std::erase_if(families, [](const Brought& brought) { return brought.family.expired(); });
    auto held = std::make_shared<Held>(std::move(theme));
    for (const auto& [name, file] : held->theme.getFontFiles()) {
        const std::shared_ptr<text::FontFamily> answering = library.findFamily(name);
        if (answering != nullptr && !isBrought(answering)) {
            continue;
        }

        std::shared_ptr<text::FontFamily> family = findBrought(name, file);
        if (family == nullptr) {
            const text::FontFamily::Faces faces{.regular = load(file), .systemFonts = library.getSystemFonts()};
            family = std::make_shared<text::FontFamily>(faces);
            families.push_back({.name = name, .file = file, .family = family});
        }

        library.addFamily(name, std::move(family), held->owner.getLifetime());
    }

    return {held, &held->theme};
}

std::shared_ptr<text::FontFamily> ThemeFonts::findBrought(const std::string& name, const std::string& file) const {
    const auto found = std::ranges::find_if(families, [&](const Brought& brought) { return brought.name == name && brought.file == file; });
    return found != families.end() ? found->family.lock() : nullptr;
}

bool ThemeFonts::isBrought(const std::shared_ptr<text::FontFamily>& family) const {
    return std::ranges::any_of(families, [&family](const Brought& brought) { return brought.family.lock() == family; });
}

} // namespace haylen::ui
