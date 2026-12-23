#include "text/FontFamilyFile.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/JsonValidator.hpp"

namespace haylen::text {

FontFamilyFile FontFamilyFile::read(const assets::Manager::Request& request) {
    const std::string_view text(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size());
    const core::Json json = core::JsonValidator::parse(text, request.path);
    core::JsonValidator::requireKnownKeys(json, {"regular", "bold", "italic", "boldItalic", "mono", "fallbacks", "systemFonts"}, "the font family \"" + request.path + "\"");

    FontFamilyFile file;
    try {
        file.regular = json.at("regular").get<std::string>();
        file.bold = json.value("bold", std::string());
        file.italic = json.value("italic", std::string());
        file.boldItalic = json.value("boldItalic", std::string());
        file.mono = json.value("mono", std::string());
        file.fallbacks = json.value("fallbacks", std::vector<std::string>());
        file.systemFonts = json.value("systemFonts", true);
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, text, "The font family \"" + request.path + "\""));
    }

    return file;
}

std::vector<std::string> FontFamilyFile::listFonts(std::string_view label) const {
    if (std::ranges::find(fallbacks, std::string()) != fallbacks.end()) {
        throw std::invalid_argument(std::string(label) + " names a fallback without a path. Give every fallback the path of its font.");
    }

    std::vector<std::string> paths;
    for (const std::string* face : {&regular, &bold, &italic, &boldItalic, &mono}) {
        if (!face->empty()) {
            paths.push_back(*face);
        }
    }

    paths.insert(paths.end(), fallbacks.begin(), fallbacks.end());
    return paths;
}

std::string FontFamilyFile::findType(const assets::Manager& manager, std::string_view label, std::string_view path) {
    std::string type = manager.findTypeForPath(path);
    if (type.empty() || !manager.handsOut<std::shared_ptr<Font>>(type)) {
        throw std::invalid_argument(std::string(label) + " names \"" + std::string(path) + "\", which is no font. Name a .ttf, .otf, .ttc or .fnt file, or a file of a font format that a plugin adds.");
    }

    return type;
}

std::shared_ptr<FontFamily> FontFamilyFile::load(assets::Manager& manager, std::string_view label, const std::shared_ptr<SystemFonts>& system) const {
    // clang-format off
    const auto loadFace = [&](const std::string& path) -> std::shared_ptr<Font> {
        return path.empty() ? nullptr : manager.load<std::shared_ptr<Font>>(findType(manager, label, path), path);
    };
    // clang-format on
    FontFamily::Faces faces{.regular = loadFace(regular), .bold = loadFace(bold), .italic = loadFace(italic), .boldItalic = loadFace(boldItalic), .mono = loadFace(mono)};
    for (const std::string& fallback : fallbacks) {
        faces.fallbacks.push_back(loadFace(fallback));
    }

    if (systemFonts) {
        faces.systemFonts = system;
    }

    return std::make_shared<FontFamily>(std::move(faces));
}

} // namespace haylen::text
