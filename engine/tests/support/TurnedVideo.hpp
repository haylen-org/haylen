#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/io/PackageReader.hpp"
#include "platform/NativeVideoDecoder.hpp"

namespace haylen::test {

// The video `video/turned.mp4`, whose upright picture of 64 by 96 pixels has a blue and a red square at the top, a white and a green one below them and black at the bottom, and which the file stores a quarter turn counterclockwise, as a phone records.
class TurnedVideo final {
  public:
    static constexpr const char* kFile = "video/turned.mp4";

    [[nodiscard]] static std::shared_ptr<io::PackageReader> open();

    // Checks that the first picture of the decoder shows upright, turned as the video of the engine turns it.
    static void expectUpright(std::unique_ptr<platform::NativeVideoDecoder> decoder, std::shared_ptr<io::PackageReader> file);

  private:
    // How far a channel of a color may lie from the one that was encoded.
    static constexpr int kTolerance = 48;

    static void expectColor(const graphics::ExternalTexture::Frame& frame, int column, int row, std::array<int, 3> color);
};

} // namespace haylen::test
