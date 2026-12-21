#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace haylen::platform::linux {

// Reads the languages the person prefers from the variables `LANGUAGE`, `LC_ALL`, `LC_MESSAGES` and `LANG`, the way gettext reads them. It compiles on every platform, so the tests of every host check it.
class LanguagesReader final {
  public:
    // The locale of a variable such as `LANG` as a BCP 47 tag, such as `pt-BR` for `pt_BR.UTF-8`. The C and POSIX locales name no language, so their tag is empty.
    [[nodiscard]] static std::string toLanguageTag(std::string_view locale);

    // The list of `LANGUAGE` in the order of preference, separated by colons, followed by the locale of messages, which is the first of `LC_ALL`, `LC_MESSAGES` and `LANG` that is set, each once. A locale of messages that names no language, such as `C`, leaves `LANGUAGE` unread.
    [[nodiscard]] static std::vector<std::string> read(std::string_view language, std::string_view all, std::string_view messages, std::string_view lang);

  private:
    static void addLanguage(std::vector<std::string>& tags, std::string_view locale);
};

} // namespace haylen::platform::linux
