#include "haylen/localization/LanguageFile.hpp"

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/localization/LanguageTag.hpp"

namespace haylen::localization {

std::string LanguageFile::getLanguage(std::string_view path) {
    const std::string stem = std::filesystem::path(path).stem().string();
    const std::optional<std::string> language = LanguageTag::parse(stem);
    if (!language) {
        throw std::runtime_error("The localization file \"" + std::string(path) + "\" is not named after a language tag. Name it after its language, such as \"en.json\", \"pt-BR.json\" or \"pt_BR.json\".");
    }

    return *language;
}

LanguageFile LanguageFile::read(std::string_view path, std::string_view text) {
    return {.language = getLanguage(path), .texts = core::JsonValidator::parse(text, path)};
}

} // namespace haylen::localization
