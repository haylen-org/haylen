#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::core {

// The texts of `haylen.json` and `plugin.json` that name environment variables of the machine that builds the app, such as `$ENV{API_HOST}`. The tooling puts their values into the manifests that a package carries and writes `$$ENV{` for a text that holds `$ENV{` itself, so a variable that is left shows a folder that the tooling did not prepare.
class EnvironmentText final {
  public:
    // Turns every `$$ENV{` of the document of the file into `$ENV{`. Throws `std::invalid_argument` with what to do for a text that names a variable.
    static void settle(Json& document, std::string_view file);

  private:
    static void settle(std::string& text, std::string_view file);

    static constexpr std::string_view kMark = "$ENV{";
};

} // namespace haylen::core
