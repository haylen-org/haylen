#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::localization {

// The texts of one language that a JSON file of the content holds, which is the asset of the type `catalog`. The file is named after its language tag, such as `locale/pt-BR.json` or `locale/pt_BR.json`, and holds the table that `Catalog::add` reads.
struct LanguageFile {
    std::string language;
    core::Json texts;

    // Reads the text of the file at a path relative to `content`, and throws `std::runtime_error` for a file that is no JSON or whose name is no language tag.
    [[nodiscard]] static LanguageFile read(std::string_view path, std::string_view text);
};

} // namespace haylen::localization
