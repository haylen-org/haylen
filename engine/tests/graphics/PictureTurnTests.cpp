#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "graphics/PictureTurn.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::graphics {

class PictureTurnTest : public ::testing::Test {
  protected:
    using Reader = platform::VideoReaderClient;

    // The rows of the upright picture of the stored rows "abc" and "def", one letter for each pixel.
    [[nodiscard]] static std::string turn(Reader::Turn value, bool mirrored) {
        std::vector<std::uint8_t> stored;
        for (const char letter : std::string("abcdef")) {
            stored.insert(stored.end(), 4, static_cast<std::uint8_t>(letter));
        }

        ExternalTexture::Frame frame;
        PictureTurn::write({.width = 3, .height = 2, .turn = value, .mirrored = mirrored}, {.read = Reader::Read::Frame, .pixels = std::as_bytes(std::span(stored)), .width = 3, .height = 2}, frame);

        std::string rows;
        for (int row = 0; row < frame.height; ++row) {
            rows += row == 0 ? "" : " ";
            for (int column = 0; column < frame.width; ++column) {
                rows += static_cast<char>(frame.pixels[static_cast<std::size_t>(row * frame.width + column) * 4U]);
            }
        }

        return rows;
    }
};

TEST_F(PictureTurnTest, MirrorsAPictureAndThenTurnsItClockwise) {
    struct Case {
        Reader::Turn turn;
        bool mirrored;
        std::string upright;
    };

    const std::vector<Case> cases{
        {Reader::Turn::None, false, "abc def"}, {Reader::Turn::Quarter, false, "da eb fc"}, {Reader::Turn::Half, false, "fed cba"}, {Reader::Turn::ThreeQuarters, false, "cf be ad"}, {Reader::Turn::None, true, "cba fed"}, {Reader::Turn::Quarter, true, "fc eb da"}, {Reader::Turn::Half, true, "def abc"}, {Reader::Turn::ThreeQuarters, true, "ad be cf"},
    };

    for (const Case& entry : cases) {
        EXPECT_EQ(turn(entry.turn, entry.mirrored), entry.upright) << "Turn " << static_cast<int>(entry.turn) << (entry.mirrored ? " mirrored." : ".");
    }
}

} // namespace haylen::graphics
