#pragma once

#include <android/native_window.h>
#include <media/NdkImageReader.h>

#include <optional>

#include "haylen/math/Color.hpp"

namespace haylen::test {

// The window of an image reader of Android, which the tests draw into as into the window of an app or of a plugin and whose images they read back.
class ImageWindow final {
  public:
    // Whether the window stores the alpha of its pixels, as the surface of a plugin does, or none, as the window of an app does.
    enum class Alpha { Stored, Opaque };

    // Throws `std::runtime_error` with the reason when Android makes no image reader.
    ImageWindow(int width, int height, Alpha alpha);
    ImageWindow(const ImageWindow&) = delete;
    ImageWindow& operator=(const ImageWindow&) = delete;
    ~ImageWindow();

    [[nodiscard]] ANativeWindow* getNative() const noexcept {
        return window;
    }

    // Takes the newest image, waiting for one within the bound, and reads its middle pixel, or answers nothing when none arrived.
    [[nodiscard]] std::optional<math::Color> readMiddle();

  private:
    int width;
    int height;
    AImageReader* reader = nullptr;
    ANativeWindow* window = nullptr;
};

} // namespace haylen::test
