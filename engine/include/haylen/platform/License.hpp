#pragma once

#include <string>

namespace haylen::platform {

// The license of a library, a font or a data file that the app ships, the ones of its plugins included: the name of the software, the SPDX name of its license, such as `MIT`, and the whole text.
struct License {
    std::string name;
    std::string license;
    std::string text;
};

} // namespace haylen::platform
