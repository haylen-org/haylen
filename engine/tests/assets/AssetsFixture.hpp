#pragma once

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::assets {

// The files of a small package with an asset of every common type, which the tests load.
class AssetsFixture : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string getFontFile() {
        const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
        return {data.begin(), data.end()};
    }

    [[nodiscard]] static std::map<std::string, std::string> getAssetFiles() {
        const std::vector<std::uint8_t> red = test::TestFiles::pngImage(4, 4, 0xFF0000FFU);
        const std::vector<std::uint8_t> blue = test::TestFiles::pngImage(2, 2, 0x0000FFFFU);
        return {
            {"content/images/red.png", std::string(red.begin(), red.end())}, {"content/images/blue.png", std::string(blue.begin(), blue.end())}, {"content/images/readme.txt", "not an asset type"}, {"content/data/config.json", R"({"speed": 3})"}, {"content/data/broken.json", "{"}, {"content/pictures/broken.png", "not a picture"}, {"content/fonts/ui.ttf", getFontFile()}, {"content/preload.json", R"({"groups": {"menu": ["images/", {"path": "data/config.json", "type": "json"}], "broken": ["data/broken.json", "images/missing.png"], "empty": []}})"},
        };
    }
};

} // namespace haylen::assets
